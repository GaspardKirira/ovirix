package org.ovirix.test;

import android.os.SystemClock;
import android.view.InputDevice;
import android.view.InputEvent;
import android.view.MotionEvent;
import java.lang.reflect.Method;
import java.util.ArrayList;

/** Shell-only test harness: injects actual Android multi-pointer MotionEvents. */
public final class TouchDriver {
    private final Object manager;
    private final Method inject;
    private final int targetUid;
    private final ArrayList<Integer> ids = new ArrayList<>();
    private final ArrayList<float[]> points = new ArrayList<>();
    private long downTime;
    private TouchDriver(int uid) throws Exception {
        if(uid<10000)throw new IllegalArgumentException("An explicit application UID is required");
        targetUid=uid;
        Class<?> type;
        try { type = Class.forName("android.hardware.input.InputManagerGlobal"); }
        catch (ClassNotFoundException e) { type = Class.forName("android.hardware.input.InputManager"); }
        manager = type.getMethod("getInstance").invoke(null);
        try { inject = type.getMethod("injectInputEvent", InputEvent.class, int.class, int.class); }
        catch (NoSuchMethodException e) { throw new IllegalStateException("Targeted UID injection unavailable; refusing unrestricted injection",e); }
    }
    private void send(int action) throws Exception {
        MotionEvent.PointerProperties[] props = new MotionEvent.PointerProperties[ids.size()];
        MotionEvent.PointerCoords[] coords = new MotionEvent.PointerCoords[ids.size()];
        for(int i=0;i<ids.size();i++) {
            props[i] = new MotionEvent.PointerProperties();props[i].id=ids.get(i);props[i].toolType=MotionEvent.TOOL_TYPE_FINGER;
            coords[i] = new MotionEvent.PointerCoords();coords[i].x=points.get(i)[0];coords[i].y=points.get(i)[1];coords[i].pressure=1;coords[i].size=.1f;
        }
        MotionEvent event=MotionEvent.obtain(downTime,SystemClock.uptimeMillis(),action,ids.size(),props,coords,0,0,1,1,0,0,InputDevice.SOURCE_TOUCHSCREEN,0);
        if(!Boolean.TRUE.equals(inject.invoke(manager,event,2,targetUid)))throw new IllegalStateException("Targeted touch injection rejected: action="+action+" pointers="+ids.size()+" uid="+targetUid);
        event.recycle();
    }
    private int down(float x,float y) throws Exception {
        if(ids.isEmpty())downTime=SystemClock.uptimeMillis();
        // Android pointer IDs are in [0,31]. Reuse a released ID during long runs.
        int id=0;while(ids.contains(id))id++;
        if(id>31)throw new IllegalStateException("No free pointer ID");
        ids.add(id);points.add(new float[]{x,y});
        send(ids.size()==1?MotionEvent.ACTION_DOWN:MotionEvent.ACTION_POINTER_DOWN|((ids.size()-1)<<MotionEvent.ACTION_POINTER_INDEX_SHIFT));return id;
    }
    private void move(int id,float x,float y) throws Exception {points.set(ids.indexOf(id),new float[]{x,y});send(MotionEvent.ACTION_MOVE);}
    private void up(int id) throws Exception {int i=ids.indexOf(id);send(ids.size()==1?MotionEvent.ACTION_UP:MotionEvent.ACTION_POINTER_UP|(i<<MotionEvent.ACTION_POINTER_INDEX_SHIFT));ids.remove(i);points.remove(i);}
    private void cancel() throws Exception {send(MotionEvent.ACTION_CANCEL);ids.clear();points.clear();}
    public static void main(String[] args) {
        try { run(args); }
        catch(Exception error) { System.err.println("TEST ABORTED: "+error+" cause="+error.getCause());System.exit(2); }
    }
    private static void run(String[] args) throws Exception {
        System.out.println("START TouchDriver main");
        String scenario=args[0];float w=Float.parseFloat(args[1]),h=Float.parseFloat(args[2]);
        if(args.length<5)throw new IllegalArgumentException("scenario width height duration targetUid required");
        TouchDriver d=new TouchDriver(Integer.parseInt(args[4]));System.out.println("TouchDriver targeted injector ready uid="+d.targetUid);float sx=w*.14f,sy=h*.76f,r=h*.115f;
        if(scenario.equals("capabilities")){System.out.println("PASS targeted UID injection supported; no events sent");return;}
        try {
        if(scenario.equals("walk")||scenario.equals("hold")||scenario.equals("sprint")) {
            int stick=d.down(sx,sy);d.move(stick,sx,sy-r);
            if(scenario.equals("sprint"))d.down(w*.79f,h*.83f);
            SystemClock.sleep(args.length>3?Long.parseLong(args[3]):3200);
        } else if(scenario.equals("explore")) {
            int stick=d.down(sx,sy);d.move(stick,sx,sy-r);d.down(w*.79f,h*.83f);
            int look=d.down(w*.64f,h*.4f);float lookX=w*.64f;
            long start=SystemClock.uptimeMillis(),lastJump=start-1000,jumpTime=0;int jump=-1;
            long duration=args.length>3?Long.parseLong(args[3]):60000;
            while(SystemClock.uptimeMillis()-start<duration){
                long now=SystemClock.uptimeMillis();
                float seconds=(now-start)/1000f;
                lookX+=1.4f*(float)Math.sin(seconds*.24f);
                d.move(look,lookX,h*.4f);
                if(jump<0&&now-lastJump>1100){jump=d.down(w*.90f,h*.77f);jumpTime=now;lastJump=now;}
                if(jump>=0&&now-jumpTime>90){d.up(jump);jump=-1;}
                SystemClock.sleep(45);
            }
        } else if(scenario.equals("multi")) {
            int stick=d.down(sx,sy);d.move(stick,sx+r*.7f,sy-r*.7f);
            int look=d.down(w*.64f,h*.4f);int run=d.down(w*.79f,h*.83f);
            for(int i=0;i<90;i++){
                d.move(look,w*.64f+i*2.6f,h*.4f+i*.3f);
                if(i==20){int jump=d.down(w*.90f,h*.77f);SystemClock.sleep(60);d.up(jump);}
                SystemClock.sleep(20);
            }
            d.up(run);
        } else if(scenario.equals("jump")) {
            int jump=d.down(w*.90f,h*.77f);SystemClock.sleep(80);d.up(jump);SystemClock.sleep(1200);
        } else if(scenario.equals("cancel")) {
            int stick=d.down(sx,sy);d.move(stick,sx+r*.6f,sy-r*.6f);d.down(w*.65f,h*.4f);SystemClock.sleep(300);d.cancel();SystemClock.sleep(1300);
        } else throw new IllegalArgumentException(scenario);
        while(!d.ids.isEmpty())d.up(d.ids.get(d.ids.size()-1));
        System.out.println("PASS injected Android touch scenario: "+scenario);
        } finally {
            if(!d.ids.isEmpty())try{d.cancel();}catch(Exception error){System.err.println("Target-only cleanup unavailable; no fallback injection: "+error);}
        }
    }
}
