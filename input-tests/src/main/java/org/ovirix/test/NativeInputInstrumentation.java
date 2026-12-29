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
                if(activity.isFinishing()||!activity.hasWindowFocus())throw new IllegalStateException("Ovirix lost window focus");
                Object queue=queueField.get(activity);
                if(queue==null)throw new IllegalStateException("Native input queue unavailable");
                sendEvent.invoke(queue,event,new Object(),false,callback);
            } catch(Throwable error){failure.set(error);completed.countDown();}
        });
        if(!completed.await(5,TimeUnit.SECONDS))throw new IllegalStateException("Native input acknowledgement timeout");
        event.recycle();
        if(failure.get()!=null)throw new IllegalStateException("Private queue dispatch failed",failure.get());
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
            intent.putExtra("ovirix.seed",arguments.getString("seed","424242"));intent.putExtra("ovirix.distance",arguments.getString("distance","2"));intent.putExtra("ovirix.diagnostics","1");
            activity=startActivitySync(intent);
            queueField=NativeActivity.class.getDeclaredField("mCurInputQueue");queueField.setAccessible(true);
            Class<?> queueType=Class.forName("android.view.InputQueue");callbackType=Class.forName("android.view.InputQueue$FinishedInputEventCallback");
            sendEvent=queueType.getDeclaredMethod("sendInputEvent",InputEvent.class,Object.class,boolean.class,callbackType);sendEvent.setAccessible(true);
            SystemClock.sleep(Long.parseLong(arguments.getString("warmup","6000")));
            float width=activity.getWindow().getDecorView().getWidth(),height=activity.getWindow().getDecorView().getHeight();
            if(width<height||height<1)throw new IllegalStateException("Expected landscape Ovirix surface");
            long duration=Long.parseLong(arguments.getString("duration","180000"));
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
            if(!ids.isEmpty())try{inject(MotionEvent.ACTION_CANCEL);}catch(Exception ignored){}
            finish(code,result);
        }
    }
}
