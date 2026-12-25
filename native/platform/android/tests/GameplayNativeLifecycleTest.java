package com.auramp.preview;

import java.util.concurrent.*;

public final class GameplayNativeLifecycleTest {
    private static native boolean entered();
    private static native void allowReturn();
    private static native int destroyed();

    public static void main(String[] args) throws Exception {
        GameplayNative game=GameplayNative.fromGameDirectory("fixture",0,0,0,0);
        ExecutorService worker=Executors.newFixedThreadPool(2);
        Future<?> render=worker.submit(() -> game.render(0,1,1));
        try {
            long deadline=System.nanoTime()+TimeUnit.SECONDS.toNanos(5);
            while (!entered() && System.nanoTime()<deadline) Thread.sleep(1);
            if(!entered())throw new AssertionError("render did not enter JNI");
            Future<Integer> health=worker.submit(game::localHealth);
            if(health.get(1,TimeUnit.SECONDS)!=100)
                throw new AssertionError("health read failed during draw");
            Future<?> close=worker.submit(game::close);
            close.get(1,TimeUnit.SECONDS);
            if(destroyed()!=0)throw new AssertionError("early native destruction");
            try { game.localHealth();throw new AssertionError("closed session still callable"); }
            catch(IllegalStateException expected){}
            game.close();
        } finally {
            allowReturn();
            render.get(5,TimeUnit.SECONDS);
            worker.shutdownNow();
        }
        if(destroyed()!=1)throw new AssertionError("native handle was not destroyed once");
        System.out.println("Concurrent JNI render, HUD poll and deferred close passed");
    }
}
