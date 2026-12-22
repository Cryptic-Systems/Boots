package com.crypticsystems.boots;

import android.app.Activity;
import android.graphics.Typeface;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

public final class MainActivity extends Activity {
    static {
        System.loadLibrary("boots_android");
    }

    private TextView status;
    private TextView feedback;

    private static native String nativeStatus(long nowMs);
    private static native String nativeSubmitMotion(float value, long nowMs);
    private static native String nativeRequestAssistance(long nowMs);
    private static native String nativeAcknowledge(long nowMs);

    private long now() {
        return SystemClock.elapsedRealtime();
    }

    private void refresh(String message) {
        status.setText(nativeStatus(now()));
        if (message != null) feedback.setText(message);
    }

    private Button action(String label, Runnable task) {
        Button button = new Button(this);
        button.setText(label);
        button.setAllCaps(false);
        button.setOnClickListener(view -> task.run());
        return button;
    }

    private void addButton(LinearLayout parent, String label, Runnable task) {
        LinearLayout.LayoutParams params = new LinearLayout.LayoutParams(
                ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        params.topMargin = dp(8);
        parent.addView(action(label, task), params);
    }

    private int dp(int value) {
        return (int) (value * getResources().getDisplayMetrics().density + 0.5f);
    }

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        ScrollView scroll = new ScrollView(this);
        LinearLayout root = new LinearLayout(this);
        root.setOrientation(LinearLayout.VERTICAL);
        root.setPadding(dp(20), dp(24), dp(20), dp(24));
        root.setGravity(Gravity.CENTER_HORIZONTAL);
        scroll.addView(root);

        TextView title = new TextView(this);
        title.setText("BOOTS");
        title.setTextSize(28);
        title.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        root.addView(title);

        TextView subtitle = new TextView(this);
        subtitle.setText("Local Guardian · Prototype Test App");
        subtitle.setTextSize(16);
        root.addView(subtitle);

        TextView warning = new TextView(this);
        warning.setText("SIMULATION ONLY — no real protection, emergency dispatch, medical assessment, or squad communication. Motion data below is synthetic.");
        warning.setTextSize(14);
        warning.setPadding(0, dp(16), 0, dp(16));
        root.addView(warning);

        status = new TextView(this);
        status.setTextSize(18);
        status.setTypeface(Typeface.MONOSPACE, Typeface.BOLD);
        status.setPadding(0, dp(16), 0, dp(16));
        root.addView(status);

        feedback = new TextView(this);
        feedback.setTextSize(14);
        root.addView(feedback);

        addButton(root, "Simulate motion observation", () ->
                refresh(nativeSubmitMotion(0.35f, now())));
        addButton(root, "Create assistance request", () ->
                refresh(nativeRequestAssistance(now())));
        addButton(root, "Acknowledge latest event", () ->
                refresh(nativeAcknowledge(now())));
        addButton(root, "Refresh local status", () -> refresh("Status refreshed."));
        refresh("Ready. No physical sensors are connected.");
        setContentView(scroll);
    }
}
