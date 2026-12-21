package io.github.androliz.eclipse;

import android.app.WallpaperManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import java.io.InputStream;

public final class Apply extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        try (InputStream stream = context.getAssets().open("eclipse.png")) {
            int id = WallpaperManager.getInstance(context).setStream(stream, null, false,
                    WallpaperManager.FLAG_SYSTEM | WallpaperManager.FLAG_LOCK);
            setResultCode(id > 0 ? 42 : 1);
        } catch (Exception e) {
            android.util.Log.e("androliz", "Wallpaper failed", e);
            setResultCode(1);
        }
    }
}
