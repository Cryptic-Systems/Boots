package com.crypticsystems.boots;

import android.app.Activity;
import android.content.Context;
import android.graphics.Typeface;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Bundle;
import android.os.SystemClock;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.util.Locale;

public final class MainActivity extends Activity implements SensorEventListener {
    static {
        System.loadLibrary("boots_android");
    }

    private TextView status;
    private TextView feedback;
    private TextView sensorInfo;
    private SensorManager sensorManager;
    private Sensor accelerometer;
    private Sensor gyroscope;
    private boolean listening;

    private static native String nativeStatus(long nowMs);
    private static native String nativeSubmitMotion(float value, long nowMs);
    private static native String nativeSubmitPhysical(int sensorKind, float value, long nowMs);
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

    private String sensorAvailability() {
        return "Accelerometer: " + (accelerometer == null ? "UNAVAILABLE" : accelerometer.getName())
                + "\nGyroscope: " + (gyroscope == null ? "UNAVAILABLE" : gyroscope.getName())
                + "\nSampling: Android NORMAL rate while app is visible";
    }

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        sensorManager = (SensorManager) getSystemService(Context.SENSOR_SERVICE);
        accelerometer = sensorManager == null ? null
                : sensorManager.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        gyroscope = sensorManager == null ? null
                : sensorManager.getDefaultSensor(Sensor.TYPE_GYROSCOPE);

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
        subtitle.setText("Local Guardian · Physical Sensor Test");
        subtitle.setTextSize(16);
        root.addView(subtitle);

        TextView warning = new TextView(this);
        warning.setText("PROTOTYPE ONLY — motion readings are not fall, injury, threat, or medical detection. This app is not a protective or emergency system.");
        warning.setTextSize(14);
        warning.setPadding(0, dp(16), 0, dp(16));
        root.addView(warning);

        sensorInfo = new TextView(this);
        sensorInfo.setTextSize(14);
        sensorInfo.setPadding(0, 0, 0, dp(12));
        root.addView(sensorInfo);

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
        sensorInfo.setText(sensorAvailability());
        refresh("Physical sensors will be sampled only while this screen is visible.");
        setContentView(scroll);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (sensorManager == null || listening) return;
        boolean registered = false;
        if (accelerometer != null) {
            registered |= sensorManager.registerListener(this, accelerometer,
                    SensorManager.SENSOR_DELAY_NORMAL);
        }
        if (gyroscope != null) {
            registered |= sensorManager.registerListener(this, gyroscope,
                    SensorManager.SENSOR_DELAY_NORMAL);
        }
        listening = registered;
        if (sensorInfo != null) {
            sensorInfo.setText(sensorAvailability() + "\nListening: " + (listening ? "YES" : "NO"));
        }
    }

    @Override
    protected void onPause() {
        if (sensorManager != null) sensorManager.unregisterListener(this);
        listening = false;
        super.onPause();
    }

    @Override
    public void onSensorChanged(SensorEvent event) {
        if (event.values == null || event.values.length < 3) return;
        double x = event.values[0];
        double y = event.values[1];
        double z = event.values[2];
        float magnitude = (float) Math.sqrt(x * x + y * y + z * z);
        long timestampMs = event.timestamp / 1_000_000L;
        if (event.sensor.getType() == Sensor.TYPE_ACCELEROMETER) {
            float normalized = Math.min(1.0f, magnitude / 40.0f);
            nativeSubmitPhysical(1, normalized, timestampMs);
            sensorInfo.setText(sensorAvailability() + String.format(Locale.US,
                    "\nAcceleration magnitude: %.2f m/s²", magnitude));
        } else if (event.sensor.getType() == Sensor.TYPE_GYROSCOPE) {
            nativeSubmitPhysical(2, magnitude, timestampMs);
            sensorInfo.setText(sensorAvailability() + String.format(Locale.US,
                    "\nAngular velocity magnitude: %.3f rad/s", magnitude));
        }
        refresh(null);
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {
        if (sensorInfo != null && accuracy == SensorManager.SENSOR_STATUS_UNRELIABLE) {
            feedback.setText("A physical sensor reported unreliable accuracy.");
        }
    }
}
