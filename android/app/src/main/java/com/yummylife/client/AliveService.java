package com.yummylife.client;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

// Runs during a life, so that Android lets the game go on while another app is open
public class AliveService extends Service {
    private static final int ALIVE_ID = 1;
    private static final int ALERT_ID = 2;
    private static final String ALIVE = "alive";
    private static final String ALERTS = "alerts";

    private static String title = "You're alive";
    private static String text = "Staying connected. Tap to go back.";
    private static boolean running;

    private PowerManager.WakeLock wakeLock;

    static void status(Context context, String status) {
        String[] parts = status.split("\n", 2);
        title = parts[0];
        text = parts.length > 1 ? parts[1] : "";
        if (running) manager(context).notify(ALIVE_ID, aliveNotification(context));
    }

    private static Notification aliveNotification(Context context) {
        return build(context, ALIVE, title, text).setOngoing(true).setOnlyAlertOnce(true).build();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        Notification n = aliveNotification(this);
        running = true;
        if (Build.VERSION.SDK_INT >= 34) {
            startForeground(ALIVE_ID, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
        } else {
            startForeground(ALIVE_ID, n);
        }
        if (wakeLock == null) {
            PowerManager power = (PowerManager) getSystemService(Context.POWER_SERVICE);
            wakeLock = power.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "YummyLife:alive");
            wakeLock.acquire();
        }
        return START_NOT_STICKY;
    }

    @Override
    public void onDestroy() {
        running = false;
        if (wakeLock != null) wakeLock.release();
        super.onDestroy();
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    static void alert(Context context, String text) {
        manager(context).notify(ALERT_ID, build(context, ALERTS, "YummyLife", text)
            .setAutoCancel(true).build());
    }

    static void clearAlert(Context context) {
        manager(context).cancel(ALERT_ID);
    }

    private static NotificationManager manager(Context context) {
        return (NotificationManager) context.getSystemService(NOTIFICATION_SERVICE);
    }

    private static Notification.Builder build(Context context, String channel, String title, String text) {
        boolean alert = channel.equals(ALERTS);
        Notification.Builder b;
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel c = new NotificationChannel(channel,
                alert ? "Starving and dying" : "Staying connected",
                alert ? NotificationManager.IMPORTANCE_HIGH : NotificationManager.IMPORTANCE_LOW);
            c.enableVibration(alert);
            manager(context).createNotificationChannel(c);
            b = new Notification.Builder(context, channel);
        } else {
            b = new Notification.Builder(context);
            if (alert) b.setPriority(Notification.PRIORITY_HIGH).setDefaults(Notification.DEFAULT_ALL);
        }
        Intent open = new Intent(context, GameActivity.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
        return b.setContentTitle(title).setContentText(text)
            .setSmallIcon(alert ? android.R.drawable.stat_sys_warning
                                : android.R.drawable.stat_notify_sync_noanim)
            .setContentIntent(PendingIntent.getActivity(context, 0, open, PendingIntent.FLAG_IMMUTABLE));
    }
}
