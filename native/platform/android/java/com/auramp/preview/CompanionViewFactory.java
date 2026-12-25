package com.auramp.preview;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;
import io.flutter.plugin.common.BinaryMessenger;
import io.flutter.plugin.common.MethodCall;
import io.flutter.plugin.common.MethodChannel;
import io.flutter.plugin.common.StandardMessageCodec;
import io.flutter.plugin.platform.PlatformView;
import io.flutter.plugin.platform.PlatformViewFactory;
import java.util.Arrays;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

/** Embedded resource-companion renderer. No web credentials or MTA player
 * admission logic enter this view. Flutter owns the authenticated HTTP link. */
public final class CompanionViewFactory extends PlatformViewFactory {
    public static final String TYPE = "com.auramp.launcher/companion_view";
    private final BinaryMessenger messenger;

    public CompanionViewFactory(BinaryMessenger messenger) {
        super(StandardMessageCodec.INSTANCE);
        this.messenger = messenger;
    }

    @Override public PlatformView create(Context context, int id, Object args) {
        String directory = args instanceof Map && ((Map<?, ?>) args).get("gameDir") instanceof String
            ? (String) ((Map<?, ?>) args).get("gameDir") : "";
        return new CompanionView(context, messenger, id, directory);
    }

    private static final class CompanionView implements PlatformView, MethodChannel.MethodCallHandler {
        private final FrameLayout container;
        private final MethodChannel channel;
        private final Handler main = new Handler(Looper.getMainLooper());
        private GameplayNative game;
        private GameplayView view;
        private boolean disposed;
        private boolean failed;

        CompanionView(Context context, BinaryMessenger messenger, int id, String directory) {
            container = new FrameLayout(context);
            TextView status = new TextView(context);
            status.setText("Loading local game assets…");
            container.addView(status);
            channel = new MethodChannel(messenger, TYPE + "/" + id);
            channel.setMethodCallHandler(this);
            if (directory.isEmpty()) {
                fail(status);
                return;
            }
            new Thread(() -> {
                GameplayNative prepared = null;
                try {
                    prepared = GameplayNative.fromGameDirectory(directory,1600,-2500,13.55,0,true);
                    if (!prepared.startCompanion()) throw new IllegalStateException("Companion session unavailable");
                    final GameplayNative ready = prepared;
                    main.post(() -> {
                        if (disposed) { ready.close(); return; }
                        try {
                            game = ready;
                            view = new GameplayView(context, ready, true);
                            container.removeAllViews();
                            container.addView(view, new FrameLayout.LayoutParams(-1,-1));
                        } catch (RuntimeException | LinkageError error) {
                            ready.close();
                            game = null;
                            view = null;
                            fail(status);
                        }
                    });
                } catch (RuntimeException | LinkageError error) {
                    if (prepared != null) prepared.close();
                    main.post(() -> { if (!disposed) fail(status); });
                }
            }, "AuraCompanionAssets").start();
        }

        private void fail(TextView status) {
            failed = true;
            container.removeAllViews();
            status.setText("3D companion unavailable. Return to the map.");
            container.addView(status);
        }

        @Override public View getView() { return container; }

        @Override public void onMethodCall(MethodCall call, MethodChannel.Result result) {
            if (!"exchange".equals(call.method)) { result.notImplemented(); return; }
            if (disposed || failed) { result.error("COMPANION_RENDER", "3D companion unavailable.", null); return; }
            Map<String,Object> reply = new HashMap<>();
            if (game == null) { reply.put("ready", false); result.success(reply); return; }
            try {
                int sequenceValue=-1, localIdValue=0;
                double[] rows=null;
                if (call.arguments != null) {
                    if (!(call.arguments instanceof Map)) throw new IllegalArgumentException("Invalid snapshot");
                    Map<?,?> data = (Map<?,?>) call.arguments;
                    Object sequence = data.get("sequence"), localId = data.get("localId"), actors = data.get("actors");
                    if (!(sequence instanceof Integer) || !(localId instanceof Integer) || !(actors instanceof List))
                        throw new IllegalArgumentException("Invalid snapshot");
                    List<?> entries = (List<?>) actors;
                    if (entries.size() < 6 || entries.size() > 96 || entries.size() % 6 != 0)
                        throw new IllegalArgumentException("Invalid roster");
                    rows = new double[entries.size()];
                    for (int i = 0; i < rows.length; i++) {
                        Object value = entries.get(i);
                        if (!(value instanceof Number)) throw new IllegalArgumentException("Invalid actor field");
                        rows[i] = ((Number) value).doubleValue();
                    }
                    sequenceValue=(Integer)sequence;localIdValue=(Integer)localId;
                }
                double[] direction=game.exchangeCompanion(sequenceValue,localIdValue,rows);
                if(direction==null){reply.put("ready",false);result.success(reply);return;}
                if (direction.length != 2) throw new IllegalStateException("Missing input");
                reply.put("ready",true);
                reply.put("direction",Arrays.asList(direction[0],direction[1]));
                result.success(reply);
            } catch (RuntimeException | LinkageError error) {
                result.error("COMPANION_RENDER","3D companion state rejected.",null);
            }
        }

        @Override public void dispose() {
            if (disposed) return;
            disposed = true;
            channel.setMethodCallHandler(null);
            if (view != null) {
                view.onPause();
                view.close();
            } else if (game != null) game.close();
            view = null;
            game = null;
            container.removeAllViews();
        }
    }
}
