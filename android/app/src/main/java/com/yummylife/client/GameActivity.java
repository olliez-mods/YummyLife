package com.yummylife.client;

import android.Manifest;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ActivityInfo;
import android.content.pm.PackageManager;
import android.graphics.Point;
import android.hardware.display.DisplayManager;
import android.net.ConnectivityManager;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.view.WindowManager;

import java.io.File;

import org.libsdl.app.SDLActivity;

public class GameActivity extends SDLActivity implements DisplayManager.DisplayListener {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL3", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT >= 30) {
            WindowManager.LayoutParams p = getWindow().getAttributes();
            p.layoutInDisplayCutoutMode = WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS;
            getWindow().setAttributes(p);
        }
        displays().registerDisplayListener(this, null);
        chooseOrientation();
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[] { Manifest.permission.POST_NOTIFICATIONS }, 1);
        }
    }

    @Override
    protected void onStart() {
        super.onStart();
        AliveService.clearAlert(this);
    }

    // runs on the game's thread, before the game
    @Override
    protected void main() {
        if (GameData.prepare(this, mLayout)) super.main();
    }

    // all called by the game, see compat/androidApp.h
    public boolean downloadStart(String url, String path) {
        return Downloader.start(url, path);
    }

    public int downloadPoll() {
        return Downloader.poll();
    }

    public String downloadError() {
        return Downloader.error();
    }

    public void downloadCancel() {
        Downloader.cancel();
    }

    public long freeBytes() {
        File folder = getExternalFilesDir(null);
        return folder == null ? -1 : folder.getUsableSpace();
    }

    public boolean micAllowed() {
        return checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED;
    }

    public void askMic() {
        runOnUiThread(() -> requestPermissions(new String[] { Manifest.permission.RECORD_AUDIO }, 2));
    }

    public boolean meteredNetwork() {
        ConnectivityManager c = (ConnectivityManager) getSystemService(Context.CONNECTIVITY_SERVICE);
        return c != null && c.isActiveNetworkMetered();
    }

    // the game reads its folder and data only once, so a new game needs a new start
    public void restart() {
        Intent start = getPackageManager().getLaunchIntentForPackage(getPackageName());
        startActivity(Intent.makeRestartActivityTask(start.getComponent()));
        Runtime.getRuntime().exit(0);
    }

    public void stayAlive(boolean alive) {
        Intent service = new Intent(this, AliveService.class);
        try {
            if (! alive) stopService(service);
            else if (Build.VERSION.SDK_INT >= 26) startForegroundService(service);
            else startService(service);
        } catch (RuntimeException e) {
            Log.w("YummyLife", "Can't stay connected in the background", e);
        }
    }

    public void aliveStatus(String text) {
        AliveService.status(this, text);
    }

    public void alert(String text) {
        AliveService.alert(this, text);
    }

    @Override
    protected void onDestroy() {
        stayAlive(false);
        displays().unregisterDisplayListener(this);
        super.onDestroy();
    }

    private DisplayManager displays() {
        return (DisplayManager) getSystemService(Context.DISPLAY_SERVICE);
    }

    // Android shrinks a landscape game on an unfolded, nearly square screen, so there any way up is fine
    private void chooseOrientation() {
        Point size = new Point();
        getWindowManager().getDefaultDisplay().getRealSize(size);
        boolean unfolded = Math.max(size.x, size.y) < Math.min(size.x, size.y) * 1.5;
        setRequestedOrientation(unfolded ? ActivityInfo.SCREEN_ORIENTATION_FULL_USER
                                         : ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE);
    }

    // SDL would ask for landscape
    @Override
    public void setOrientationBis(int w, int h, boolean resizable, String hint) {
        chooseOrientation();
    }

    @Override
    public void onDisplayChanged(int displayId) {
        chooseOrientation();
    }

    @Override
    public void onDisplayAdded(int displayId) {}

    @Override
    public void onDisplayRemoved(int displayId) {}
}
