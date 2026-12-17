package com.yummylife.client;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.util.Log;
import android.view.Gravity;
import android.view.ViewGroup;
import android.view.WindowManager;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.FileReader;
import java.io.FilterInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

// Before the game: each game (ohol, ahap, 2hol) has a folder, and base has only our
// own files, for picking one. Our own files come with the app, see bundleData.sh,
// and are put in every folder again after an update. The game data is downloaded
// by the game itself.
class GameData {
    private static final String BUNDLE = "client.zip";
    private static final String STAMP = ".clientFiles";
    private static final List<String> GAMES = Arrays.asList("ohol", "ahap", "2hol");

    // false if the game can't run
    static boolean prepare(Activity activity, ViewGroup layout) {
        File root = activity.getExternalFilesDir(null);
        if (root == null) return true;

        String stamp;
        long size;
        try {
            stamp = "" + activity.getPackageManager().getPackageInfo(activity.getPackageName(), 0).lastUpdateTime;
            size = activity.getAssets().openFd(BUNDLE).getLength();
        } catch (IOException | PackageManager.NameNotFoundException e) {
            return true; // an app without our files, they are already there
        }

        List<File> todo = new ArrayList<>();
        try {
            moveOldInstall(root);
            for (String name : new String[] { "base", "ohol", "ahap", "2hol" }) {
                File folder = new File(root, name);
                if (! name.equals("base") && ! folder.isDirectory()) continue;
                if (! stamp.equals(readLine(new File(folder, STAMP)))) todo.add(folder);
            }
        } catch (IOException e) {
            return failed(activity, e);
        }
        if (todo.isEmpty()) return true;

        ProgressBar bar = new ProgressBar(activity, null, android.R.attr.progressBarStyleHorizontal);
        LinearLayout box = new LinearLayout(activity);
        activity.runOnUiThread(() -> {
            TextView text = new TextView(activity);
            text.setText("Getting the game ready");
            text.setTextColor(Color.WHITE);
            text.setGravity(Gravity.CENTER);
            box.setOrientation(LinearLayout.VERTICAL);
            box.setGravity(Gravity.CENTER);
            box.setPadding(120, 0, 120, 0);
            box.setBackgroundColor(Color.BLACK);
            bar.setMax(1000);
            box.addView(text);
            box.addView(bar, new LinearLayout.LayoutParams(-1, -2));
            layout.addView(box, new ViewGroup.LayoutParams(-1, -1));
            activity.getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        });

        try {
            long[] read = { 0 };
            long total = size * todo.size();
            for (File folder : todo) {
                unpack(activity, folder, read, size, total, bar);
                write(new File(folder, STAMP), stamp + "\n");
            }
        } catch (IOException e) {
            return failed(activity, e);
        } finally {
            activity.runOnUiThread(() -> {
                layout.removeView(box);
                activity.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            });
        }
        return true;
    }

    // before there were game folders, everything was here
    private static void moveOldInstall(File inRoot) throws IOException {
        File version = new File(inRoot, "dataVersionNumber.txt");
        if (! version.exists()) return;

        String game = "ohol";
        if ("1".equals(readLine(new File(inRoot, "isAHAP.txt")))) game = "ahap";
        else {
            try {
                if (Integer.parseInt(readLine(version)) >= 20000) game = "2hol";
            } catch (NumberFormatException ignored) {}
        }
        File folder = new File(inRoot, game);
        if (! folder.isDirectory() && ! folder.mkdirs()) throw new IOException("Can't make " + folder);

        File[] children = inRoot.listFiles();
        if (children == null) return;
        for (File f : children) {
            String name = f.getName();
            if (name.equals("base") || GAMES.contains(name) || name.equals("game.txt") ||
                name.equals("pick.flag") || name.equals("dataVersionNumber.txt")) continue;
            if (! f.renameTo(new File(folder, name))) throw new IOException("Can't move " + name);
        }
        // last, so that a move cut short is finished next time
        if (! version.renameTo(new File(folder, version.getName()))) throw new IOException("Can't move the version");
        if (! new File(inRoot, "game.txt").exists()) write(new File(inRoot, "game.txt"), game + "\n");
    }

    // settings never replace the player's own, and 2HOL's come before the usual ones
    private static void unpack(Activity activity, File inFolder, long[] read, long size, long total,
                               ProgressBar bar)
            throws IOException {
        boolean thol = inFolder.getName().equals("2hol");
        long start = read[0];
        try (InputStream in = new FilterInputStream(activity.getAssets().open(BUNDLE)) {
                @Override
                public int read(byte[] b, int off, int len) throws IOException {
                    int n = super.read(b, off, len);
                    if (n > 0) read[0] += n;
                    return n;
                }
            }; ZipInputStream zip = new ZipInputStream(in)) {
            byte[] buffer = new byte[65536];
            String root = inFolder.getCanonicalPath() + File.separator;
            for (ZipEntry e; (e = zip.getNextEntry()) != null; ) {
                String name = e.getName();
                if (e.isDirectory()) continue;
                if (name.startsWith("settings2hol/")) {
                    if (! thol) continue;
                    name = "settings/" + name.substring(13);
                }
                File f = new File(inFolder, name);
                if (! f.getCanonicalPath().startsWith(root)) throw new IOException("Bad name " + name);
                if (name.startsWith("settings/") && f.exists()) continue;
                f.getParentFile().mkdirs();
                try (OutputStream out = new FileOutputStream(f)) {
                    for (int n; (n = zip.read(buffer)) > 0; ) out.write(buffer, 0, n);
                }
                bar.setProgress((int) (read[0] * 1000 / total));
            }
        }
        read[0] = start + size;
    }

    private static String readLine(File inFile) {
        try (BufferedReader r = new BufferedReader(new FileReader(inFile))) {
            String line = r.readLine();
            return line == null ? "" : line.trim();
        } catch (IOException e) {
            return "";
        }
    }

    private static void write(File inFile, String inText) throws IOException {
        try (OutputStream out = new FileOutputStream(inFile)) {
            out.write(inText.getBytes("UTF-8"));
        }
    }

    private static boolean failed(Activity activity, IOException e) {
        CountDownLatch closed = new CountDownLatch(1);
        Log.e("YummyLife", "Can't get the game ready", e);
        activity.runOnUiThread(() -> new AlertDialog.Builder(activity)
            .setTitle("Can't get the game ready")
            .setMessage("Is there 1.5 GB of free space? Start the app to try again.\n\n" + e.getMessage())
            .setCancelable(false)
            .setPositiveButton("Close", (d, w) -> closed.countDown())
            .show());
        try {
            closed.await();
        } catch (InterruptedException ignored) {}
        return false;
    }
}
