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
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

public final class MainActivity extends Activity implements SensorEventListener {
    static { System.loadLibrary("boots_android"); }

    private TextView status;
    private TextView feedback;
    private TextView sensorInfo;
    private SensorManager sensorManager;
    private final List<Sensor> detectedSensors = new ArrayList<>();
    private boolean listening;

    private static native String nativeStatus(long nowMs);
    private static native String nativeSubmitMotion(float value, long nowMs);
    private static native String nativeSubmitPhysical(int sensorKind, float value, long nowMs);
    private static native String nativeRequestAssistance(long nowMs);
    private static native String nativeAcknowledge(long nowMs);

    private long now() { return SystemClock.elapsedRealtime(); }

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

    private void discoverSensors() {
        detectedSensors.clear();
        if (sensorManager == null) return;
        int[] types = {
                Sensor.TYPE_ACCELEROMETER, Sensor.TYPE_GYROSCOPE,
                Sensor.TYPE_MAGNETIC_FIELD, Sensor.TYPE_PRESSURE,
                Sensor.TYPE_LIGHT, Sensor.TYPE_PROXIMITY,
                Sensor.TYPE_AMBIENT_TEMPERATURE, Sensor.TYPE_RELATIVE_HUMIDITY
        };
        for (int type : types) {
            Sensor sensor = sensorManager.getDefaultSensor(type);
            if (sensor != null) detectedSensors.add(sensor);
        }
    }

    private String sensorAvailability() {
        StringBuilder text = new StringBuilder("Detected physical sensors (optional):");
        if (detectedSensors.isEmpty()) text.append("\nNo supported sensors detected.");
        for (Sensor sensor : detectedSensors) {
            text.append("\n• ").append(sensor.getName())
                    .append(" — ").append(sensorLabel(sensor.getType()));
        }
        text.append("\nSampling: Android NORMAL rate while app is visible");
        return text.toString();
    }

    private String sensorLabel(int type) {
        switch (type) {
            case Sensor.TYPE_ACCELEROMETER: return "accelerometer";
            case Sensor.TYPE_GYROSCOPE: return "gyroscope";
            case Sensor.TYPE_MAGNETIC_FIELD: return "magnetometer";
            case Sensor.TYPE_PRESSURE: return "barometer";
            case Sensor.TYPE_LIGHT: return "ambient light";
            case Sensor.TYPE_PROXIMITY: return "proximity";
            case Sensor.TYPE_AMBIENT_TEMPERATURE: return "ambient temperature";
            case Sensor.TYPE_RELATIVE_HUMIDITY: return "relative humidity";
            default: return "other";
        }
    }

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        sensorManager = (SensorManager) getSystemService(Context.SENSOR_SERVICE);
        discoverSensors();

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
        subtitle.setText("Local Guardian · Multi-Sensor Field Test");
        subtitle.setTextSize(16);
        root.addView(subtitle);

        TextView warning = new TextView(this);
        warning.setText("PROTOTYPE ONLY — readings are raw device observations, not calibrated body measurements or fall, injury, threat, or medical detection. Not a protective or emergency system.");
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
        refresh("Optional sensors are discovered automatically; unavailable sensors do not block operation.");
        setContentView(scroll);
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (sensorManager == null || listening) return;
        boolean registered = false;
        for (Sensor sensor : detectedSensors) {
            registered |= sensorManager.registerListener(this, sensor, SensorManager.SENSOR_DELAY_NORMAL);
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
        if (event.values == null || event.values.length == 0) return;
        int type = event.sensor.getType();
        float value;
        int kind;
        switch (type) {
            case Sensor.TYPE_ACCELEROMETER:
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0]
                        + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                value = Math.min(1.0f, value / 40.0f); kind = 1; break;
            case Sensor.TYPE_GYROSCOPE:
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0]
                        + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                kind = 2; break;
            case Sensor.TYPE_MAGNETIC_FIELD:
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0]
                        + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                kind = 3; break;
            case Sensor.TYPE_PRESSURE: value = event.values[0]; kind = 4; break;
            case Sensor.TYPE_LIGHT: value = event.values[0]; kind = 5; break;
            case Sensor.TYPE_PROXIMITY: value = event.values[0]; kind = 6; break;
            case Sensor.TYPE_AMBIENT_TEMPERATURE: value = event.values[0]; kind = 7; break;
            default: return; // Relative humidity remains capability-discovered until its observation contract is added.
        }
        long timestampMs = event.timestamp / 1_000_000L;
        String result = nativeSubmitPhysical(kind, value, timestampMs);
        sensorInfo.setText(sensorAvailability() + String.format(Locale.US,
                "\nLatest %s reading: %.3f", sensorLabel(type), value));
        refresh(result);
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {
        if (sensorInfo != null && accuracy == SensorManager.SENSOR_STATUS_UNRELIABLE) {
            feedback.setText(sensorLabel(sensor.getType()) + " reported unreliable accuracy.");
        }
    }
}
