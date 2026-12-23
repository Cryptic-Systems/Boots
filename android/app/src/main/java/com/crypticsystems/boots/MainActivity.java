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
import java.util.HashMap;
import java.util.List;
import java.util.Locale;
import java.util.Map;

public final class MainActivity extends Activity implements SensorEventListener {
    static { System.loadLibrary("boots_android"); }

    private TextView status;
    private TextView feedback;
    private TextView sensorInfo;
    private SensorManager sensorManager;
    private final List<Sensor> detectedSensors = new ArrayList<>();
    private final Map<Integer, String> latestReadings = new HashMap<>();
    private final float[] gravityEstimate = new float[3];
    private boolean gravityInitialized;
    private long lastAccelerometerTimestampNs;
    private boolean listening;
    private final float[] rotationMatrix = new float[9];
    private final float[] orientationAngles = new float[3];

    private static native String nativeStatus(long nowMs);
    private static native String nativeSubmitMotion(float value, long nowMs);
    private static native String nativeSubmitPhysical(int sensorKind, float value,
                                                        long eventTimestampMs, long nowMs);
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
                Sensor.TYPE_AMBIENT_TEMPERATURE, Sensor.TYPE_RELATIVE_HUMIDITY,
                Sensor.TYPE_LINEAR_ACCELERATION, Sensor.TYPE_GRAVITY,
                Sensor.TYPE_ROTATION_VECTOR, Sensor.TYPE_GEOMAGNETIC_ROTATION_VECTOR
        };
        for (int type : types) {
            Sensor sensor = sensorManager.getDefaultSensor(type);
            if (sensor != null) detectedSensors.add(sensor);
        }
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
            case Sensor.TYPE_LINEAR_ACCELERATION: return "linear acceleration";
            case Sensor.TYPE_GRAVITY: return "gravity estimate";
            case Sensor.TYPE_ROTATION_VECTOR: return "rotation vector";
            case Sensor.TYPE_GEOMAGNETIC_ROTATION_VECTOR: return "geomagnetic rotation vector";
            default: return "other";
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

    private void renderSensorInfo() {
        StringBuilder text = new StringBuilder(sensorAvailability());
        text.append("\n\nLive readings:");
        if (latestReadings.isEmpty()) text.append("\nWaiting for first sensor events…");
        for (Sensor sensor : detectedSensors) {
            String reading = latestReadings.get(sensor.getType());
            text.append("\n").append(sensorLabel(sensor.getType())).append(": ")
                    .append(reading == null ? "waiting for event" : reading);
        }
        text.append("\n\nProximity test: slowly cover the sensor aperture near the top earpiece/bezel, not only the camera lens.");
        sensorInfo.setText(text.toString());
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
        renderSensorInfo();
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
        if (sensorInfo != null) renderSensorInfo();
    }

    @Override
    protected void onPause() {
        if (sensorManager != null) sensorManager.unregisterListener(this);
        listening = false;
        // Re-establish gravity baseline after backgrounding; the phone may have moved.
        gravityInitialized = false;
        lastAccelerometerTimestampNs = 0L;
        super.onPause();
    }

    private float linearAccelerationMagnitude(SensorEvent event) {
        float[] values = event.values;
        if (!gravityInitialized) {
            System.arraycopy(values, 0, gravityEstimate, 0, 3);
            gravityInitialized = true;
            lastAccelerometerTimestampNs = event.timestamp;
            return 0.0f;
        }
        float dt = Math.max(0.001f, (event.timestamp - lastAccelerometerTimestampNs) / 1_000_000_000.0f);
        lastAccelerometerTimestampNs = event.timestamp;
        // Low-pass gravity estimate; subtract it so stationary gravity does not
        // masquerade as wearer movement. The time-based filter adapts to rate.
        float alpha = (float) Math.exp(-dt / 0.8f);
        float x = values[0] - gravityEstimate[0];
        float y = values[1] - gravityEstimate[1];
        float z = values[2] - gravityEstimate[2];
        for (int i = 0; i < 3; i++) gravityEstimate[i] =
                alpha * gravityEstimate[i] + (1.0f - alpha) * values[i];
        float magnitude = (float) Math.sqrt(x*x + y*y + z*z);
        return magnitude < 0.15f ? 0.0f : magnitude;
    }

    @Override
    public void onSensorChanged(SensorEvent event) {
        if (event.values == null || event.values.length == 0) return;
        int type = event.sensor.getType();
        float value;
        int kind;
        String display;
        switch (type) {
            case Sensor.TYPE_ACCELEROMETER: {
                if (event.values.length < 3) return;
                float rawMagnitude = (float) Math.sqrt(event.values[0]*event.values[0]
                        + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                float linearMagnitude = linearAccelerationMagnitude(event);
                value = Math.min(1.0f, linearMagnitude / 20.0f);
                kind = 1;
                display = String.format(Locale.US,
                        "movement %.2f m/s² (raw total %.2f m/s²)", linearMagnitude, rawMagnitude);
                break;
            }
            case Sensor.TYPE_GYROSCOPE:
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0]
                        + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                kind = 2; display = String.format(Locale.US, "%.3f rad/s", value); break;
            case Sensor.TYPE_MAGNETIC_FIELD:
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0]
                        + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                kind = 3; display = String.format(Locale.US, "%.2f µT", value); break;
            case Sensor.TYPE_PRESSURE:
                value = event.values[0]; kind = 4;
                display = String.format(Locale.US, "%.2f hPa", value); break;
            case Sensor.TYPE_LIGHT:
                value = event.values[0]; kind = 5;
                display = String.format(Locale.US, "%.1f lux", value); break;
            case Sensor.TYPE_PROXIMITY: {
                value = event.values[0]; kind = 6;
                boolean near = value < event.sensor.getMaximumRange();
                display = String.format(Locale.US, "%s (%.2f cm; max %.2f cm)",
                        near ? "NEAR" : "FAR", value, event.sensor.getMaximumRange());
                break;
            }
            case Sensor.TYPE_AMBIENT_TEMPERATURE:
                value = event.values[0]; kind = 7;
                display = String.format(Locale.US, "%.2f °C", value); break;
            case Sensor.TYPE_RELATIVE_HUMIDITY:
                value = event.values[0]; kind = 8;
                display = String.format(Locale.US, "%.1f %%", value); break;
            case Sensor.TYPE_LINEAR_ACCELERATION: {
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0] + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                kind = 9; display = String.format(Locale.US, "%.2f m/s² (Android linear sensor)", value); break;
            }
            case Sensor.TYPE_GRAVITY: {
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0] + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                kind = 10; display = String.format(Locale.US, "%.2f m/s² (gravity magnitude)", value); break;
            }
            case Sensor.TYPE_ROTATION_VECTOR:
            case Sensor.TYPE_GEOMAGNETIC_ROTATION_VECTOR: {
                SensorManager.getRotationMatrixFromVector(rotationMatrix, event.values);
                SensorManager.getOrientation(rotationMatrix, orientationAngles);
                value = (float) Math.toDegrees(orientationAngles[0]);
                value = (value + 360.0f) % 360.0f;
                kind = 11;
                display = String.format(Locale.US, "heading %.1f° magnetic; pitch %.1f°; roll %.1f°", value, Math.toDegrees(orientationAngles[1]), Math.toDegrees(orientationAngles[2]));
                break;
            }
            default: return;
        }
        long eventTimestampMs = event.timestamp / 1_000_000L;
        String result = nativeSubmitPhysical(kind, value, eventTimestampMs, now());
        latestReadings.put(type, display);
        renderSensorInfo();
        refresh(result);
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {
        if (sensorInfo != null && accuracy == SensorManager.SENSOR_STATUS_UNRELIABLE) {
            feedback.setText(sensorLabel(sensor.getType()) + " reported unreliable accuracy.");
        }
    }
}
