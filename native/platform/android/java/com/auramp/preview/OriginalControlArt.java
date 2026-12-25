package com.auramp.preview;

import android.graphics.Bitmap;
import android.graphics.BitmapFactory;
import java.io.File;
import java.util.HashMap;
import java.util.Map;

/** Optional original HUD textures from the owner's private imported controls directory. */
public final class OriginalControlArt implements AutoCloseable {
    private final Map<String,Bitmap> images=new HashMap<>();
    private static final String[] NAMES={"fist","lockon","left","right","up","down","arrow_hud","radar_north"};
    public OriginalControlArt(String directory){
        if(directory==null)return;
        File root=new File(directory,"controls");
        for(String name:NAMES){
            File file=new File(root,name+".png");
            if(!file.isFile()||file.length()<=0||file.length()>1024*1024)continue;
            try{
                BitmapFactory.Options probe=new BitmapFactory.Options();probe.inJustDecodeBounds=true;
                BitmapFactory.decodeFile(file.getPath(),probe);
                if(probe.outWidth<=0||probe.outHeight<=0||probe.outWidth>512||probe.outHeight>512)continue;
                Bitmap bitmap=BitmapFactory.decodeFile(file.getPath());
                if(bitmap!=null)images.put(name,bitmap);
            }catch(RuntimeException ignored){/* Keep the original vector fallback. */}
        }
    }
    public Bitmap get(String name){return images.get(name);}
    @Override public void close(){for(Bitmap bitmap:images.values())bitmap.recycle();images.clear();}
}
