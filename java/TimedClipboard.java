package com.ziran.modules;

import android.content.ClipData;
import android.content.ClipDescription;
import android.content.ClipboardManager;
import android.content.Context;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.PersistableBundle;
import java.nio.charset.StandardCharsets;
import java.util.UUID;
import org.json.JSONObject;

public final class TimedClipboard {
    private static final String DONE = "{\"state\":\"done\"}";
    private static final String PENDING = "{\"state\":\"pending\"}";
    private static final String ERROR = "{\"state\":\"error\"}";
    private static final String TOKEN = "org.ziranlang.clipboard.TOKEN";
    private final Context context;
    private final Handler main = new Handler(Looper.getMainLooper());
    private volatile String state = DONE;
    private volatile boolean closed;
    private Runnable expiry;

    public TimedClipboard(Context context) {
        this.context = context;
    }

    public String call(String input) {
        if (closed || input == null || input.length() > 25000)
            return ERROR;
        try {
            JSONObject request = new JSONObject(input);
            String command = request.getString("command");
            if (command.equals("tick"))
                return DONE;
            if (command.equals("status"))
                return state;
            if (!command.equals("write") || state.equals(PENDING))
                return ERROR;
            String value = request.getString("value");
            Object seconds = request.get("seconds");
            if (!(seconds instanceof Integer) || value.indexOf('\0') >= 0
                || value.getBytes(StandardCharsets.UTF_8).length >= 4096)
                return ERROR;
            int duration = (Integer) seconds;
            if (duration < 0 || duration > 3600)
                return ERROR;
            state = PENDING;
            if (!main.post(() -> write(value, duration)))
                state = ERROR;
            return state;
        } catch (Exception ex) {
            return ERROR;
        }
    }

    private void write(String value, int duration) {
        if (closed)
            return;
        try {
            ClipboardManager clipboard =
                (ClipboardManager) context.getSystemService(Context.CLIPBOARD_SERVICE);
            if (clipboard == null) {
                state = ERROR;
                return;
            }
            String token = UUID.randomUUID().toString();
            ClipData clip = ClipData.newPlainText(token, value);
            if (Build.VERSION.SDK_INT >= 24) {
                PersistableBundle extras = new PersistableBundle();
                extras.putBoolean("android.content.extra.IS_SENSITIVE", true);
                extras.putString(TOKEN, token);
                clip.getDescription().setExtras(extras);
            }
            clipboard.setPrimaryClip(clip);
            if (expiry != null)
                main.removeCallbacks(expiry);
            expiry = null;
            if (duration > 0 && !value.isEmpty()) {
                expiry = () -> clear(clipboard, token);
                main.postDelayed(expiry, duration * 1000L);
            }
            state = DONE;
        } catch (RuntimeException ex) {
            state = ERROR;
        }
    }

    private void clear(ClipboardManager clipboard, String token) {
        expiry = null;
        try {
            ClipDescription current = clipboard.getPrimaryClipDescription();
            if (current == null || current.getLabel() == null
                || !token.contentEquals(current.getLabel()))
                return;
            if (Build.VERSION.SDK_INT >= 24
                && (current.getExtras() == null
                    || !token.equals(current.getExtras().getString(TOKEN))))
                return;
            if (Build.VERSION.SDK_INT >= 28)
                clipboard.clearPrimaryClip();
            else
                clipboard.setPrimaryClip(ClipData.newPlainText("", ""));
        } catch (RuntimeException ex) {
            // Android limits clipboard reads to the foreground application.
        }
    }

    public void close() {
        closed = true;
    }
}
