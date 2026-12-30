package org.ovirix.test;

import android.app.Activity;
import android.app.Instrumentation;
import android.app.NativeActivity;
import android.content.ComponentName;
import android.content.Intent;
import android.os.Bundle;
import android.os.SystemClock;
import android.util.Log;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.MotionEvent;
import java.lang.reflect.Field;
import java.lang.reflect.Method;
import java.lang.reflect.Proxy;
import java.util.ArrayList;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.InputStreamReader;
import java.util.regex.Pattern;
import java.util.regex.Matcher;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;

/** Test APK only. Sends real MotionEvents to this NativeActivity's private InputQueue.
 * It never calls InputManager and cannot deliver gestures to another application. */
public final class NativeInputInstrumentation extends Instrumentation {
    private Bundle arguments;
    private Activity activity;
    private Field queueField;
    private Method sendEvent;
    private Class<?> callbackType;
    private final ArrayList<Integer> ids = new ArrayList<>();
    private final ArrayList<float[]> points = new ArrayList<>();
    private long downTime;
    private boolean restoringFocus;
    private long focusPauseMillis;
    private static final class WindowFocusLost extends Exception {}
    private java.lang.Process ownedLog;
    private final AtomicReference<Sample> sample=new AtomicReference<>();
    private final AtomicReference<Throwable> logFailure=new AtomicReference<>();
    private static final class Sample {
        final double x,y,z,yaw,pitch;final boolean ground;final long received;
        Sample(Matcher m){x=Double.parseDouble(m.group(1));y=Double.parseDouble(m.group(2));z=Double.parseDouble(m.group(3));yaw=Double.parseDouble(m.group(4));pitch=Double.parseDouble(m.group(5));ground=m.group(6).equals("1");received=SystemClock.uptimeMillis();}
    }
    private static final class Waypoint {
        double x,y,z;String checkpoint="";
        Waypoint(String row){String[] p=row.split(",",4);x=Double.parseDouble(p[0]);y=Double.parseDouble(p[1]);z=Double.parseDouble(p[2]);if(p.length>3)checkpoint=p[3];}
    }
    private void readOwnTelemetry() throws Exception {
        ownedLog=new ProcessBuilder("logcat","-b","main","-v","raw","--pid="+android.os.Process.myPid(),"-T","1","Ovirix:V","*:S").redirectErrorStream(true).start();
        Thread reader=new Thread(()->{
            Pattern pattern=Pattern.compile("Player: pos=([-0-9.]+),([-0-9.]+),([-0-9.]+) yaw=([-0-9.]+) pitch=([-0-9.]+) ground=([01])");
            try(BufferedReader in=new BufferedReader(new InputStreamReader(ownedLog.getInputStream()))){String line;while((line=in.readLine())!=null){Matcher m=pattern.matcher(line);if(m.find())sample.set(new Sample(m));}}
            catch(Throwable error){logFailure.set(error);}
        },"OvirixOwnTelemetry");reader.setDaemon(true);reader.start();
        long deadline=SystemClock.uptimeMillis()+15000;
        while(sample.get()==null&&SystemClock.uptimeMillis()<deadline){if(logFailure.get()!=null)throw new IllegalStateException("Own telemetry reader failed",logFailure.get());SystemClock.sleep(50);}
        if(sample.get()==null)throw new IllegalStateException("No player telemetry from own process");
    }
    private static double wrap(double value){return Math.atan2(Math.sin(value),Math.cos(value));}
    private static double clamp(double value,double low,double high){return Math.max(low,Math.min(high,value));}
    private void panorama(float width,float height) throws Exception {
        String[] views=arguments.getString("views","0:0,1.57:0").split(",");int index=0;
        for(String view:views){
            String[] angles=view.split(":");double yaw=Double.parseDouble(angles[0]),pitch=Double.parseDouble(angles[1]);
            Sample state=sample.get(),previous=state;double predictedYaw=state.yaw,predictedPitch=state.pitch;
            float x=width*.64f,y=height*.4f;int finger=down(x,y);long deadline=SystemClock.uptimeMillis()+30000;
            while(Math.abs(wrap(yaw-predictedYaw))>.015||Math.abs(pitch-predictedPitch)>.015){
                if(SystemClock.uptimeMillis()>deadline)throw new IllegalStateException("Panorama orientation timeout");
                state=sample.get();if(SystemClock.uptimeMillis()-state.received>3000)throw new IllegalStateException("Panorama telemetry stale");
                if(state!=previous){predictedYaw=state.yaw;predictedPitch=state.pitch;previous=state;}
                double dx=clamp(wrap(yaw-predictedYaw)*.6,-.09,.09),dy=clamp((pitch-predictedPitch)*.6,-.05,.05);
                x+=dx*height/2.8;y-=dy*height/2.8;predictedYaw=wrap(predictedYaw+dx);predictedPitch+=dy;
                if(x>width*.88f||x<width*.52f||y<height*.2f||y>height*.6f){up(finger);x=width*.64f;y=height*.4f;finger=down(x,y);}
                move(finger,x,y);SystemClock.sleep(45);
            }
            up(finger);SystemClock.sleep(350);state=sample.get();
            Log.i("OvirixTest","QUALIFICATION panorama view; index="+(++index)+"; pos="+state.x+","+state.y+","+state.z+"; yaw="+state.yaw+"; pitch="+state.pitch);
            SystemClock.sleep(Long.parseLong(arguments.getString("view_wait","10000")));
        }
    }
    private void guided(float width,float height,long timeout) throws Exception {
        String filename=arguments.getString("route","qualification-route.csv");
        if(!filename.matches("[A-Za-z0-9_.-]+"))throw new IllegalArgumentException("Route must be inside Ovirix files");
        ArrayList<Waypoint> path=new ArrayList<>();
        try(BufferedReader in=new BufferedReader(new FileReader(new File(getTargetContext().getFilesDir(),filename)))){String row;while((row=in.readLine())!=null)if(!row.isEmpty())path.add(new Waypoint(row));}
        if(path.size()<2)throw new IllegalArgumentException("Route needs at least two positions");
        // Keep every corner/checkpoint, while coalescing straight four-metre steps.
        for(int i=1;i+1<path.size();){Waypoint a=path.get(i-1),b=path.get(i),c=path.get(i+1);
            double cross=(b.x-a.x)*(c.z-b.z)-(b.z-a.z)*(c.x-b.x);
            if(b.checkpoint.isEmpty()&&Math.abs(cross)<.001&&Math.hypot(c.x-a.x,c.z-a.z)<=16)path.remove(i);else i++;
        }
        Sample state=sample.get();if(Math.hypot(state.x-path.get(0).x,state.z-path.get(0).z)>3)throw new IllegalStateException("Route does not start at this player's actual position");
        long start=SystemClock.uptimeMillis(),lastProgress=start,lastJump=start-1200,jumpTime=0,accountedPause=focusPauseMillis;int jump=-1,index=1;
        int stick=down(width*.14f,height*.76f);down(width*.79f,height*.83f);int look=down(width*.64f,height*.4f);
        float lookX=width*.64f,lookY=height*.4f;double predictedYaw=state.yaw,predictedPitch=state.pitch;Sample previous=null;
        Log.i("OvirixTest","QUALIFICATION exploration begin; route=guided-native-queue; points="+path.size());
        while(index<path.size()){
            long additionalPause=focusPauseMillis-accountedPause;start+=additionalPause;lastProgress+=additionalPause;accountedPause=focusPauseMillis;
            long now=SystemClock.uptimeMillis();if(now-start>timeout)throw new IllegalStateException("Guided route time budget exhausted at point "+index);
            state=sample.get();if(state==null||now-state.received>3000)throw new IllegalStateException("Player telemetry stalled");
            if(state!=previous){predictedYaw=state.yaw;predictedPitch=state.pitch;previous=state;}
            Waypoint target=path.get(index);double distance=Math.hypot(target.x-state.x,target.z-state.z);
            if(distance<.65&&Math.abs(target.y-state.y)<.6&&state.ground){
                index++;lastProgress=now;
                if(!target.checkpoint.isEmpty()){
                    while(!ids.isEmpty())up(ids.get(ids.size()-1));jump=-1;
                    Log.i("OvirixTest","QUALIFICATION waypoint checkpoint; name="+target.checkpoint+"; pos="+state.x+","+state.y+","+state.z);
                    Log.i("OvirixTest","QUALIFICATION checkpoint pause begin; name="+target.checkpoint);
                    SystemClock.sleep(Long.parseLong(arguments.getString("checkpoint_wait","0")));
                    Log.i("OvirixTest","QUALIFICATION checkpoint pause end; name="+target.checkpoint);
                    state=sample.get();predictedYaw=state.yaw;predictedPitch=state.pitch;previous=state;
                    stick=down(width*.14f,height*.76f);down(width*.79f,height*.83f);
                    lookX=width*.64f;lookY=height*.4f;look=down(lookX,lookY);
                    lastProgress=SystemClock.uptimeMillis();
                }
                if(index==path.size())break;
                continue;
            }
            if(now-lastProgress>45000)throw new IllegalStateException("Route stalled at point "+index+" target="+target.x+","+target.y+","+target.z+" actual="+state.x+","+state.y+","+state.z);
            double wanted=Math.atan2(target.x-state.x,-(target.z-state.z)),error=wrap(wanted-predictedYaw);
            double pitch=clamp(Math.atan2(target.y-state.y,Math.max(distance,.3))*.35,-.2,.25);
            double yawDelta=clamp(error*.6,-.09,.09),pitchDelta=clamp((pitch-predictedPitch)*.5,-.04,.04);
            lookX+=yawDelta*height/2.8;lookY-=pitchDelta*height/2.8;predictedYaw=wrap(predictedYaw+yawDelta);predictedPitch+=pitchDelta;
            if(lookX>width*.88f||lookX<width*.52f||lookY<height*.2f||lookY>height*.6f){up(look);lookX=width*.64f;lookY=height*.4f;look=down(lookX,lookY);}
            move(look,lookX,lookY);
            double strength=target.y>state.y+.15?.28:target.y<state.y-1?.55:1.;if(distance<2)strength=Math.min(strength,.18);if(Math.abs(error)>.7)strength=0;
            move(stick,width*.14f,(float)(height*(.76-.115*strength)));
            if(jump<0&&now-lastJump>1050){jump=down(width*.90f,height*.77f);jumpTime=now;lastJump=now;}
            if(jump>=0&&now-jumpTime>90){up(jump);jump=-1;}
            SystemClock.sleep(45);
        }
        while(!ids.isEmpty())up(ids.get(ids.size()-1));state=sample.get();
        Log.i("OvirixTest","QUALIFICATION exploration end; route=guided-native-queue; reached=true; seconds="+(SystemClock.uptimeMillis()-start)/1000.+"; pos="+state.x+","+state.y+","+state.z);
    }

    @Override public void onCreate(Bundle args) { arguments=args;start(); }

    private void inject(int action) throws Exception {
        MotionEvent.PointerProperties[] properties=new MotionEvent.PointerProperties[ids.size()];
        MotionEvent.PointerCoords[] coordinates=new MotionEvent.PointerCoords[ids.size()];
        for(int i=0;i<ids.size();i++){
            properties[i]=new MotionEvent.PointerProperties();properties[i].id=ids.get(i);properties[i].toolType=MotionEvent.TOOL_TYPE_FINGER;
            coordinates[i]=new MotionEvent.PointerCoords();coordinates[i].x=points.get(i)[0];coordinates[i].y=points.get(i)[1];coordinates[i].pressure=1;coordinates[i].size=.1f;
        }
        MotionEvent event=MotionEvent.obtain(downTime,SystemClock.uptimeMillis(),action,ids.size(),properties,coordinates,0,0,1,1,0,0,InputDevice.SOURCE_TOUCHSCREEN,0);
        CountDownLatch completed=new CountDownLatch(1);
        AtomicReference<Throwable> failure=new AtomicReference<>();
        Object callback=Proxy.newProxyInstance(callbackType.getClassLoader(),new Class<?>[]{callbackType},(object,method,args)->{
            if(method.getName().equals("onFinishedInputEvent")){
                if(!Boolean.TRUE.equals(args[1]))failure.set(new IllegalStateException("Native input was not handled"));
                completed.countDown();
            }
            return null;
        });
        runOnMainSync(()->{
            try {
                if(activity.isFinishing())throw new IllegalStateException("Ovirix activity is finishing");
                if(!activity.hasWindowFocus())throw new WindowFocusLost();
                Object queue=queueField.get(activity);
                if(queue==null)throw new IllegalStateException("Native input queue unavailable");
                sendEvent.invoke(queue,event,new Object(),false,callback);
            } catch(Throwable error){failure.set(error);completed.countDown();}
        });
        if(!completed.await(5,TimeUnit.SECONDS))throw new IllegalStateException("Native input acknowledgement timeout");
        event.recycle();
        if(failure.get() instanceof WindowFocusLost){
            if((action&MotionEvent.ACTION_MASK)==MotionEvent.ACTION_CANCEL)return; // Native focus loss already cancelled the controls.
            if(restoringFocus)throw new IllegalStateException("Focus lost again while restoring own pointers");
            restoreAfterFocusLoss(action);return;
        }
        if(failure.get()!=null)throw new IllegalStateException("Private queue dispatch failed",failure.get());
    }
    private void restoreAfterFocusLoss(int action) throws Exception {
        long start=SystemClock.uptimeMillis();restoringFocus=true;
        Log.i("OvirixTest","QUALIFICATION checkpoint pause begin; name=focus");
        ArrayList<Integer> savedIds=new ArrayList<>(ids);ArrayList<float[]> savedPoints=new ArrayList<>(points);
        try {
            boolean[] focused={false};
            do {
                runOnMainSync(()->focused[0]=!activity.isFinishing()&&activity.hasWindowFocus());
                if(!focused[0])SystemClock.sleep(100);
                if(SystemClock.uptimeMillis()-start>60000)throw new IllegalStateException("Own Ovirix window did not regain focus; no external gestures sent");
            }while(!focused[0]);
            // NativeActivity clears every finger on focus loss. Rebuild only
            // this private queue's still-held pointers with acknowledged DOWNs.
            int kind=action&MotionEvent.ACTION_MASK;
            int released=kind==MotionEvent.ACTION_UP?0:kind==MotionEvent.ACTION_POINTER_UP?(action&MotionEvent.ACTION_POINTER_INDEX_MASK)>>MotionEvent.ACTION_POINTER_INDEX_SHIFT:-1;
            ids.clear();points.clear();downTime=SystemClock.uptimeMillis();
            for(int i=0;i<savedIds.size();++i)if(i!=released){
                ids.add(savedIds.get(i));points.add(savedPoints.get(i));
                inject(ids.size()==1?MotionEvent.ACTION_DOWN:MotionEvent.ACTION_POINTER_DOWN|((ids.size()-1)<<8));
            }
            long telemetryDeadline=SystemClock.uptimeMillis()+3000;
            while(sample.get()!=null&&SystemClock.uptimeMillis()-sample.get().received>800&&SystemClock.uptimeMillis()<telemetryDeadline)SystemClock.sleep(50);
        } finally {
            ids.clear();ids.addAll(savedIds);points.clear();points.addAll(savedPoints);restoringFocus=false;
            focusPauseMillis+=SystemClock.uptimeMillis()-start;
            Log.i("OvirixTest","QUALIFICATION checkpoint pause end; name=focus");
        }
    }
    private int down(float x,float y) throws Exception {
        if(ids.isEmpty())downTime=SystemClock.uptimeMillis();
        int id=0;while(ids.contains(id))id++;
        if(id>31)throw new IllegalStateException("Pointer ID exhaustion");
        ids.add(id);points.add(new float[]{x,y});
        inject(ids.size()==1?MotionEvent.ACTION_DOWN:MotionEvent.ACTION_POINTER_DOWN|((ids.size()-1)<<8));return id;
    }
    private void move(int id,float x,float y) throws Exception {points.set(ids.indexOf(id),new float[]{x,y});inject(MotionEvent.ACTION_MOVE);}
    private void up(int id) throws Exception {int index=ids.indexOf(id);inject(ids.size()==1?MotionEvent.ACTION_UP:MotionEvent.ACTION_POINTER_UP|(index<<8));ids.remove(index);points.remove(index);}

    @Override public void onStart() {
        Bundle result=new Bundle();int code=Activity.RESULT_CANCELED;
        try {
            if(!getTargetContext().getPackageName().equals("com.gaspardkirira.ovirix"))throw new IllegalStateException("Wrong instrumentation target");
            Intent intent=new Intent().setComponent(new ComponentName("com.gaspardkirira.ovirix","android.app.NativeActivity"));
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK|Intent.FLAG_ACTIVITY_CLEAR_TASK);
            String seed=arguments.getString("seed","424242");if(!seed.equals("random"))intent.putExtra("ovirix.seed",seed);
            intent.putExtra("ovirix.distance",arguments.getString("distance","2"));intent.putExtra("ovirix.diagnostics","1");intent.putExtra("ovirix.trace_hz","5");
            for(String key:new String[]{"position","look"})if(arguments.containsKey(key))intent.putExtra("ovirix."+key,arguments.getString(key));
            activity=startActivitySync(intent);
            queueField=NativeActivity.class.getDeclaredField("mCurInputQueue");queueField.setAccessible(true);
            Class<?> queueType=Class.forName("android.view.InputQueue");callbackType=Class.forName("android.view.InputQueue$FinishedInputEventCallback");
            sendEvent=queueType.getDeclaredMethod("sendInputEvent",InputEvent.class,Object.class,boolean.class,callbackType);sendEvent.setAccessible(true);
            SystemClock.sleep(Long.parseLong(arguments.getString("warmup","6000")));
            if(arguments.getString("focus_probe","0").equals("1"))runOnMainSync(()->{
                // Reproduce a transient focus overlay inside Ovirix only.
                activity.getWindow().getDecorView().postDelayed(()->{
                    android.app.Dialog overlay=new android.app.Dialog(activity);
                    android.widget.TextView text=new android.widget.TextView(activity);text.setText("Ovirix qualification: transient focus loss");text.setPadding(32,32,32,32);
                    overlay.setContentView(text);overlay.show();
                    activity.getWindow().getDecorView().postDelayed(overlay::dismiss,2000);
                },8000);
            });
            float width=activity.getWindow().getDecorView().getWidth(),height=activity.getWindow().getDecorView().getHeight();
            if(width<height||height<1)throw new IllegalStateException("Expected landscape Ovirix surface");
            long duration=Long.parseLong(arguments.getString("duration","180000"));
            String mode=arguments.getString("mode","curved");
            if(mode.equals("finish")){
                runOnMainSync(activity::finish);long deadline=SystemClock.uptimeMillis()+10000;boolean[] destroyed={false};
                do{runOnMainSync(()->destroyed[0]=activity.isDestroyed());if(!destroyed[0])SystemClock.sleep(100);}while(!destroyed[0]&&SystemClock.uptimeMillis()<deadline);
                if(!destroyed[0])throw new IllegalStateException("Owned NativeActivity did not finish");
                Log.i("OvirixTest","QUALIFICATION owned activity destroyed");result.putString("stream","PASS: owned NativeActivity destroyed\n");code=Activity.RESULT_OK;return;
            }
            if(mode.equals("guided")||mode.equals("telemetry")||mode.equals("panorama")){
                readOwnTelemetry();Sample actual=sample.get();Log.i("OvirixTest","Own-process native telemetry confirmed: "+actual.x+","+actual.y+","+actual.z);
                if(mode.equals("guided"))guided(width,height,duration);
                if(mode.equals("panorama"))panorama(width,height);
                SystemClock.sleep(Long.parseLong(arguments.getString("postwait","0")));
                result.putString("stream","PASS: native queue "+mode+" completed\n");code=Activity.RESULT_OK;return;
            }
            Log.i("OvirixTest","QUALIFICATION exploration begin; route=NativeActivity.InputQueue; course=curved-rebased; duration_ms="+duration+"; size="+width+"x"+height);
            int stick=down(width*.14f,height*.76f);move(stick,width*.14f,height*(.76f-.115f));
            down(width*.79f,height*.83f);int look=down(width*.64f,height*.4f);float lookX=width*.64f;
            long start=SystemClock.uptimeMillis(),lastJump=start-1200,jumpTime=0;int jump=-1;
            while(SystemClock.uptimeMillis()-start<duration){
                long now=SystemClock.uptimeMillis();float seconds=(now-start)/1000f;
                // Keep turning sufficiently to leave obstacles instead of holding
                // forward against one wall. Rebase the finger inside the display.
                lookX+=1.5f+2.3f*(float)Math.sin(seconds*.22f);
                if(lookX>width*.88f||lookX<width*.52f){
                    up(look);lookX=width*.64f;look=down(lookX,height*.4f);
                }
                move(look,lookX,height*.4f);
                if(jump<0&&now-lastJump>1100){jump=down(width*.90f,height*.77f);jumpTime=now;lastJump=now;}
                if(jump>=0&&now-jumpTime>90){up(jump);jump=-1;}
                SystemClock.sleep(45);
            }
            while(!ids.isEmpty())up(ids.get(ids.size()-1));
            Log.i("OvirixTest","QUALIFICATION exploration end; route=NativeActivity.InputQueue");
            // Keep this exact world alive while the host qualifies pause/resume.
            SystemClock.sleep(Long.parseLong(arguments.getString("postwait","0")));
            result.putString("stream","PASS: native queue exploration completed\n");code=Activity.RESULT_OK;
        } catch(Throwable error){
            result.putString("stream","FAIL: "+error+" cause="+error.getCause()+"\n");Log.e("OvirixTest","Qualification failed",error);
        } finally {
            if(ownedLog!=null)ownedLog.destroy();
            if(!ids.isEmpty())try{inject(MotionEvent.ACTION_CANCEL);}catch(Exception ignored){}
            finish(code,result);
        }
    }
}
