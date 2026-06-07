package com.clipboard.app;

import android.accessibilityservice.AccessibilityService;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.PowerManager;
import android.provider.Settings;
import android.util.Base64;
import android.util.Log;
import android.view.accessibility.AccessibilityEvent;

import org.json.JSONArray;
import org.json.JSONException;
import org.json.JSONObject;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;

public class ClipboardService extends AccessibilityService {
    private static final String TAG = "ClipboardService";
    private static final String CACHE_FILE_NAME = "clipboard_service_cache.json";
    private static final Object CACHE_LOCK = new Object();

    private static ClipboardService s_instance;
    private static volatile boolean s_qtReady = false;

    private String m_lastSignature = "";
    private ClipboardManager m_clipboardManager;
    private final ClipboardManager.OnPrimaryClipChangedListener m_clipboardListener =
            this::handlePrimaryClipChanged;

    private static native boolean isQtReady();
    private static native void sendTextToQt(String text);
    private static native void sendImageToQt(byte[] imageBytes);

    @Override
    protected void onServiceConnected() {
        super.onServiceConnected();
        s_instance = this;
        m_clipboardManager = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        if (m_clipboardManager != null) {
            m_clipboardManager.addPrimaryClipChangedListener(m_clipboardListener);
        }
        requestBatteryOptimizationExemption(this);
        drainCacheIfQtReady(this);
        handlePrimaryClipChanged();
    }

    @Override
    public void onAccessibilityEvent(AccessibilityEvent event) {
        if (event == null) {
            return;
        }

        int eventType = event.getEventType();
        if (eventType != AccessibilityEvent.TYPE_WINDOW_STATE_CHANGED
                && eventType != AccessibilityEvent.TYPE_VIEW_CLICKED
                && eventType != AccessibilityEvent.TYPE_VIEW_FOCUSED) {
            return;
        }

        handlePrimaryClipChanged();
    }

    @Override
    public void onInterrupt() {
    }

    @Override
    public void onDestroy() {
        if (m_clipboardManager != null) {
            m_clipboardManager.removePrimaryClipChangedListener(m_clipboardListener);
            m_clipboardManager = null;
        }
        if (s_instance == this) {
            s_instance = null;
        }
        s_qtReady = false;
        super.onDestroy();
    }

    private void handlePrimaryClipChanged() {
        if (m_clipboardManager == null) {
            m_clipboardManager = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        }

        if (m_clipboardManager == null || !m_clipboardManager.hasPrimaryClip()) {
            return;
        }

        ClipData clipData;
        try {
            clipData = m_clipboardManager.getPrimaryClip();
        } catch (SecurityException exception) {
            Log.w(TAG, "Clipboard read is blocked by Android", exception);
            return;
        }

        if (clipData == null || clipData.getItemCount() == 0) {
            return;
        }

        String signature = buildSignature(clipData);
        if (signature.equals(m_lastSignature)) {
            return;
        }
        m_lastSignature = signature;

        for (int i = 0; i < clipData.getItemCount(); ++i) {
            ClipData.Item item = clipData.getItemAt(i);
            if (item == null) {
                continue;
            }

            CharSequence text = item.getText();
            if (text != null) {
                deliverText(text.toString());
                continue;
            }

            Uri uri = item.getUri();
            if (uri != null) {
                byte[] imageBytes = readUriBytes(uri);
                if (imageBytes != null && imageBytes.length > 0) {
                    deliverImage(imageBytes);
                }
            }
        }
    }

    public static void notifyQtStarted(Context context) {
        s_qtReady = true;
        Context appContext = context != null ? context.getApplicationContext() : null;
        if (appContext == null && s_instance != null) {
            appContext = s_instance.getApplicationContext();
        }
        if (appContext != null) {
            drainCacheIfQtReady(appContext);
            requestBatteryOptimizationExemption(appContext);
        }
    }

    public static void notifyQtStopped() {
        s_qtReady = false;
    }

    public static void requestBatteryOptimizationExemption(Context context) {
        if (context == null || Build.VERSION.SDK_INT < Build.VERSION_CODES.M) {
            return;
        }

        PowerManager powerManager =
                (PowerManager) context.getSystemService(Context.POWER_SERVICE);
        if (powerManager == null || powerManager.isIgnoringBatteryOptimizations(context.getPackageName())) {
            return;
        }

        Intent intent = new Intent(Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS);
        intent.setData(Uri.parse("package:" + context.getPackageName()));
        intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
        try {
            context.startActivity(intent);
        } catch (Exception exception) {
            Log.w(TAG, "Unable to request battery optimization exemption", exception);
        }
    }

    private static void drainCacheIfQtReady(Context context) {
        if (context == null || !nativeQtReady()) {
            return;
        }

        JSONArray cachedItems;
        synchronized (CACHE_LOCK) {
            cachedItems = readCacheLocked(context);
            writeCacheLocked(context, new JSONArray());
        }

        JSONArray failedItems = new JSONArray();
        for (int i = 0; i < cachedItems.length(); ++i) {
            JSONObject item = cachedItems.optJSONObject(i);
            if (item == null || !deliverCachedItem(item)) {
                failedItems.put(item);
            }
        }

        if (failedItems.length() > 0) {
            synchronized (CACHE_LOCK) {
                JSONArray existingItems = readCacheLocked(context);
                for (int i = 0; i < existingItems.length(); ++i) {
                    failedItems.put(existingItems.opt(i));
                }
                writeCacheLocked(context, failedItems);
            }
        }
    }

    private void deliverText(String text) {
        if (text == null || text.isEmpty()) {
            return;
        }

        if (nativeQtReady()) {
            try {
                sendTextToQt(text);
                return;
            } catch (Throwable throwable) {
                s_qtReady = false;
                Log.w(TAG, "Qt text delivery failed; caching item", throwable);
            }
        }

        cacheText(this, text);
    }

    private void deliverImage(byte[] imageBytes) {
        if (imageBytes == null || imageBytes.length == 0) {
            return;
        }

        if (nativeQtReady()) {
            try {
                sendImageToQt(imageBytes);
                return;
            } catch (Throwable throwable) {
                s_qtReady = false;
                Log.w(TAG, "Qt image delivery failed; caching item", throwable);
            }
        }

        cacheImage(this, imageBytes);
    }

    private static boolean deliverCachedItem(JSONObject item) {
        String type = item.optString("type", "");
        try {
            if ("text".equals(type)) {
                sendTextToQt(item.optString("data", ""));
                return true;
            }
            if ("image".equals(type)) {
                byte[] bytes = Base64.decode(item.optString("data", ""), Base64.DEFAULT);
                sendImageToQt(bytes);
                return true;
            }
        } catch (Throwable throwable) {
            s_qtReady = false;
            Log.w(TAG, "Cached clipboard delivery failed", throwable);
        }
        return false;
    }

    private static boolean nativeQtReady() {
        if (!s_qtReady) {
            return false;
        }

        try {
            return isQtReady();
        } catch (Throwable throwable) {
            s_qtReady = false;
            return false;
        }
    }

    private static void cacheText(Context context, String text) {
        JSONObject object = new JSONObject();
        try {
            object.put("type", "text");
            object.put("data", text);
            appendCacheItem(context, object);
        } catch (JSONException exception) {
            Log.w(TAG, "Unable to cache text clipboard item", exception);
        }
    }

    private static void cacheImage(Context context, byte[] imageBytes) {
        JSONObject object = new JSONObject();
        try {
            object.put("type", "image");
            object.put("data", Base64.encodeToString(imageBytes, Base64.NO_WRAP));
            appendCacheItem(context, object);
        } catch (JSONException exception) {
            Log.w(TAG, "Unable to cache image clipboard item", exception);
        }
    }

    private static void appendCacheItem(Context context, JSONObject item) {
        if (context == null || item == null) {
            return;
        }

        synchronized (CACHE_LOCK) {
            JSONArray items = readCacheLocked(context);
            items.put(item);
            writeCacheLocked(context, items);
        }
    }

    private static JSONArray readCacheLocked(Context context) {
        File file = getCacheFile(context);
        if (!file.exists()) {
            return new JSONArray();
        }

        try (FileInputStream inputStream = new FileInputStream(file);
             ByteArrayOutputStream outputStream = new ByteArrayOutputStream()) {
            byte[] buffer = new byte[8192];
            int read;
            while ((read = inputStream.read(buffer)) != -1) {
                outputStream.write(buffer, 0, read);
            }
            String json = new String(outputStream.toByteArray(), StandardCharsets.UTF_8);
            return new JSONArray(json);
        } catch (IOException | JSONException exception) {
            Log.w(TAG, "Unable to read clipboard cache", exception);
            return new JSONArray();
        }
    }

    private static void writeCacheLocked(Context context, JSONArray items) {
        File file = getCacheFile(context);
        try (FileOutputStream outputStream = new FileOutputStream(file, false)) {
            outputStream.write(items.toString().getBytes(StandardCharsets.UTF_8));
        } catch (IOException exception) {
            Log.w(TAG, "Unable to write clipboard cache", exception);
        }
    }

    private static File getCacheFile(Context context) {
        return new File(context.getFilesDir(), CACHE_FILE_NAME);
    }

    private byte[] readUriBytes(Uri uri) {
        try (InputStream inputStream = getContentResolver().openInputStream(uri);
             ByteArrayOutputStream outputStream = new ByteArrayOutputStream()) {
            if (inputStream == null) {
                return null;
            }

            byte[] buffer = new byte[8192];
            int read;
            while ((read = inputStream.read(buffer)) != -1) {
                outputStream.write(buffer, 0, read);
            }
            return outputStream.toByteArray();
        } catch (IOException | SecurityException exception) {
            Log.w(TAG, "Unable to read clipboard URI: " + uri, exception);
            return null;
        }
    }

    private static String buildSignature(ClipData clipData) {
        StringBuilder builder = new StringBuilder();
        for (int i = 0; i < clipData.getItemCount(); ++i) {
            ClipData.Item item = clipData.getItemAt(i);
            if (item == null) {
                continue;
            }
            CharSequence text = item.getText();
            Uri uri = item.getUri();
            if (text != null) {
                builder.append("text:").append(text);
            } else if (uri != null) {
                builder.append("uri:").append(uri);
            }
            builder.append('\n');
        }
        return builder.toString();
    }
}
