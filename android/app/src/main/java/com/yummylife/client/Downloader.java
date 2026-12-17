package com.yummylife.client;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.SocketTimeoutException;
import java.net.URL;
import java.net.UnknownHostException;

// One download at a time in the background, for gameSource/downloadProcess.h
class Downloader {
    static final int RUNNING = 0, DONE = 1, FAILED = 2;

    private static volatile int state = DONE;
    private static volatile String error = "";
    private static volatile boolean cancelled = false;
    private static Thread thread;

    static synchronized boolean start(String url, String path) {
        if (state == RUNNING) return false;
        state = RUNNING;
        error = "";
        cancelled = false;
        thread = new Thread(() -> run(url, path), "download");
        thread.start();
        return true;
    }

    static int poll() {
        return state;
    }

    static String error() {
        return error;
    }

    static void cancel() {
        cancelled = true;
        Thread t = thread;
        if (t == null) return;
        t.interrupt();
        try {
            t.join(5000);
        } catch (InterruptedException e) {
            Thread.currentThread().interrupt();
        }
    }

    private static void run(String address, String path) {
        File file = new File(path);
        HttpURLConnection c = null;
        try {
            URL url = new URL(address);
            // GitHub sends archives on to another host
            for (int hops = 0; ; hops++) {
                c = (HttpURLConnection) url.openConnection();
                c.setConnectTimeout(20000);
                c.setReadTimeout(30000);
                c.setInstanceFollowRedirects(false);
                c.setRequestProperty("User-Agent", "YummyLife");
                int code = c.getResponseCode();
                if (code / 100 == 3 && hops < 5 && c.getHeaderField("Location") != null) {
                    url = new URL(url, c.getHeaderField("Location"));
                    c.disconnect();
                    continue;
                }
                if (code == 404) throw new IOException("the server doesn't have that address.");
                if (code != 200) throw new IOException("the server answered " + code + ".");
                break;
            }
            byte[] buffer = new byte[65536];
            try (InputStream in = c.getInputStream(); OutputStream out = new FileOutputStream(file)) {
                for (int n; (n = in.read(buffer)) > 0; ) {
                    if (cancelled) throw new IOException("cancelled.");
                    out.write(buffer, 0, n);
                }
            }
            if (cancelled) throw new IOException("cancelled.");
            state = DONE;
        } catch (UnknownHostException e) {
            fail(file, "No internet connection.");
        } catch (SocketTimeoutException e) {
            fail(file, "The download timed out.");
        } catch (IOException | RuntimeException e) {
            String text = e.getMessage() == null ? e.toString() : e.getMessage();
            fail(file, text.endsWith(".") ? "Download failed: " + text : "Download failed: " + text + ".");
        } finally {
            if (c != null) c.disconnect();
        }
    }

    private static void fail(File inFile, String inText) {
        inFile.delete();
        error = inText;
        state = FAILED;
    }
}
