package com.crypticsystems.boots;

import android.app.Activity;
import android.content.Context;
import android.graphics.Typeface;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.provider.Settings;
import android.util.AtomicFile;
import android.view.Gravity;
import android.view.ViewGroup;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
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
    private LinearLayout timelineContainer;
    private LinearLayout peerStateContainer;
    private PeerStateStore peerStateStore;
    private boolean peerStateReady;
    private SensorManager sensorManager;
    private final Handler dashboardHandler = new Handler(Looper.getMainLooper());
    private final Runnable dashboardTicker = new Runnable() {
        @Override public void run() {
            if (listening && sensorInfo != null) {
                renderSensorInfo();
                dashboardHandler.postDelayed(this, 250L);
            }
        }
    };
    private final List<Sensor> detectedSensors = new ArrayList<>();
    private final Map<Integer, String> latestReadings = new HashMap<>();
    private final Map<Integer, Long> latestSampleTimesMs = new HashMap<>();
    private final Map<Integer, Integer> sensorAccuracies = new HashMap<>();
    private final Map<Integer, Boolean> registrationStates = new HashMap<>();
    private final float[] gravityEstimate = new float[3];
    private boolean gravityInitialized;
    private long lastAccelerometerTimestampNs;
    private boolean listening;
    private final float[] rotationMatrix = new float[9];
    private final float[] orientationAngles = new float[3];

    private static native String nativeStatus(long nowMs);
    private static native String nativeSubmitMotion(float value, long nowMs);
    private static native String nativeEstimateTilt(float ax, float ay, float az, long eventTimestampNs);
    private static native String nativeUpdateGyroscope(float gx, float gy, float gz, long eventTimestampNs);
    private static native void nativeResetOrientation();
    private static native String nativeUpdateRotationVector(float heading, float pitch, float roll,
            long eventTimestampNs, boolean geomagnetic, int accuracy);
    private static native String nativeSubmitPhysical(int sensorKind, float value,
                                                        long eventTimestampMs, long nowMs);
    private static native String nativeRequestAssistance(long nowMs);
    private static native String nativeAcknowledge(long nowMs);
    private static native String nativeTimelineSnapshot(long nowMs);
    private static native String nativeExportTimeline(long nowMs, long sessionMarker);
    private static native String nativeRestoreTimeline(String archive, long nowMs, long sessionMarker);
    private static native String nativeAcknowledgeTimeline(long sequence, long nowMs);
    private static native String nativeResolveTimeline(long sequence, long nowMs);
    private static native String nativeCancelTimeline(long sequence, long nowMs);
    private static native boolean nativeInitializePeerState();
    private static native boolean nativeRestorePeerState(byte[] archive);
    private static native byte[] nativeExportPeerState();
    private static native String nativeProvisionLocalTestPeer(long peerId);
    private static native String nativeRevokeLocalTestPeer(long peerId, long nowMs);
    private static native String nativePeerStateSnapshot();

    private long now() { return SystemClock.elapsedRealtime(); }

    private PeerStateStore.NativeCodec peerStateCodec() {
        return new PeerStateStore.NativeCodec() {
            @Override public boolean initializeEmpty() { return nativeInitializePeerState(); }
            @Override public boolean restore(byte[] archive) { return nativeRestorePeerState(archive); }
            @Override public byte[] export() { return nativeExportPeerState(); }
        };
    }

    private void persistPeerState() {
        persistPeerState(null);
    }

    private void persistPeerState(byte[] rollbackState) {
        if (!peerStateReady || peerStateStore == null) return;
        if (!peerStateStore.save(peerStateCodec())) {
            // Do not leave an unpersisted revocation looking successful in memory.
            if (rollbackState != null) nativeRestorePeerState(rollbackState);
            peerStateReady = false;
            if (feedback != null) feedback.setText(
                    "SQUAD STORAGE FAILURE — change was not confirmed or retained. Squad admission is disabled; local guardian remains operational.");
        }
        renderPeerState();
    }

    private void renderPeerState() {
        if (peerStateContainer == null) return;
        peerStateContainer.removeAllViews();
        TextView snapshot = new TextView(this);
        snapshot.setText(peerStateReady ? nativePeerStateSnapshot()
                : "SQUAD PEER STORAGE: UNAVAILABLE · squad admission disabled");
        snapshot.setTextSize(13);
        peerStateContainer.addView(snapshot);
    }

    private long bootSessionMarker() {
        try {
            int bootCount = Settings.Global.getInt(
                    getContentResolver(), Settings.Global.BOOT_COUNT);
            return bootCount < 0 ? 0L : ((long) bootCount) + 1L;
        } catch (Settings.SettingNotFoundException | SecurityException unavailable) {
            return 0L;
        }
    }

    private AtomicFile timelineArchiveFile() {
        return new AtomicFile(new File(getFilesDir(), "local-event-timeline-v1.archive"));
    }

    private void restoreTimeline() {
        AtomicFile archiveFile = timelineArchiveFile();
        File base = archiveFile.getBaseFile();
        File backup = new File(base.getPath() + ".bak");
        if (!base.exists() && !backup.exists()) return;
        long marker = bootSessionMarker();
        if (marker == 0L) {
            archiveFile.delete();
            return;
        }
        try (FileInputStream input = archiveFile.openRead();
             ByteArrayOutputStream output = new ByteArrayOutputStream()) {
            byte[] buffer = new byte[4096];
            int total = 0;
            int count;
            while ((count = input.read(buffer)) != -1) {
                total += count;
                if (total > 65536) {
                    archiveFile.delete();
                    return;
                }
                output.write(buffer, 0, count);
            }
            String serialized = new String(output.toByteArray(), StandardCharsets.UTF_8);
            String result = nativeRestoreTimeline(serialized, now(), marker);
            if (result == null || !result.startsWith("Timeline archive restored")) {
                archiveFile.delete();
                return;
            }
        } catch (IOException failure) {
            // Keep the local guardian running; a later successful save may replace this archive.
        }
    }

    private void persistTimeline() {
        long marker = bootSessionMarker();
        if (marker == 0L) return; // Fail closed: never persist timestamps without a reboot-stable session ID.
        String serialized = nativeExportTimeline(now(), marker);
        if (serialized == null || serialized.isEmpty()) return;
        AtomicFile archiveFile = timelineArchiveFile();
        FileOutputStream output = null;
        try {
            output = archiveFile.startWrite();
            output.write(serialized.getBytes(StandardCharsets.UTF_8));
            archiveFile.finishWrite(output);
        } catch (IOException failure) {
            if (output != null) archiveFile.failWrite(output);
            if (feedback != null)
                feedback.setText("Local timeline save failed; current in-memory history remains available.");
        }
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

    private int[] monitoredSensorTypes() {
        return new int[] { Sensor.TYPE_ACCELEROMETER, Sensor.TYPE_GYROSCOPE,
                Sensor.TYPE_MAGNETIC_FIELD, Sensor.TYPE_PRESSURE, Sensor.TYPE_LIGHT,
                Sensor.TYPE_PROXIMITY, Sensor.TYPE_AMBIENT_TEMPERATURE,
                Sensor.TYPE_RELATIVE_HUMIDITY, Sensor.TYPE_LINEAR_ACCELERATION,
                Sensor.TYPE_GRAVITY, Sensor.TYPE_ROTATION_VECTOR,
                Sensor.TYPE_GEOMAGNETIC_ROTATION_VECTOR };
    }

    private long freshnessLimitMs(int type) {
        switch (type) {
            case Sensor.TYPE_ACCELEROMETER:
            case Sensor.TYPE_GYROSCOPE:
            case Sensor.TYPE_LINEAR_ACCELERATION:
            case Sensor.TYPE_GRAVITY: return 5000L;
            case Sensor.TYPE_ROTATION_VECTOR:
            case Sensor.TYPE_GEOMAGNETIC_ROTATION_VECTOR:
            case Sensor.TYPE_MAGNETIC_FIELD: return 15000L;
            case Sensor.TYPE_LIGHT: return 5000L; // light changes must be visible promptly; old values age out quickly
            default: return 120000L; // other on-change environmental sensors can remain silent while stable
        }
    }

    private Sensor findDefaultSensor(int type) {
        return sensorManager == null ? null : sensorManager.getDefaultSensor(type);
    }

    private String sensorAvailability() {
        int supported = 0;
        for (int type : monitoredSensorTypes()) if (findDefaultSensor(type) != null) supported++;
        return "CAPABILITY SUMMARY\n" + supported + " of " + monitoredSensorTypes().length
                + " sensor types available on this phone.";
    }

    private void renderSensorInfo() {
        StringBuilder text = new StringBuilder(sensorAvailability());
        List<String> unsupported = new ArrayList<>();
        for (int type : monitoredSensorTypes()) {
            if (findDefaultSensor(type) == null) unsupported.add(sensorLabel(type));
        }
        text.append("\n\nUNSUPPORTED SENSORS (").append(unsupported.size()).append("):");
        if (unsupported.isEmpty()) {
            text.append("\n  None — all monitored sensor types are available.");
        } else {
            for (int i = 0; i < unsupported.size(); i++) {
                text.append("\n  ").append(i + 1).append(". ").append(unsupported.get(i));
            }
        }
        text.append("\n\nSENSOR HEALTH (live while app is visible):");
        long current = now();
        for (int type : monitoredSensorTypes()) {
            Sensor sensor = findDefaultSensor(type);
            if (sensor == null) continue;
            text.append("\n\n").append(sensorLabel(type)).append(": ");
            boolean registered = Boolean.TRUE.equals(registrationStates.get(type));
            Long sampleTime = latestSampleTimesMs.get(type);
            if (!registered) text.append("AVAILABLE · listener not active");
            else if (sampleTime == null) text.append("WAITING · no sample received yet");
            else {
                long age = Math.max(0L, current - sampleTime);
                text.append(age <= freshnessLimitMs(type) ? "FRESH" : "STALE")
                        .append(" · last sample ").append(age).append(" ms ago");
            }
            Integer accuracy = sensorAccuracies.get(type);
            if (accuracy != null) {
                if (accuracy == SensorManager.SENSOR_STATUS_UNRELIABLE) text.append(" · accuracy unreliable");
                else if (accuracy == SensorManager.SENSOR_STATUS_ACCURACY_LOW) text.append(" · accuracy low");
                else if (accuracy == SensorManager.SENSOR_STATUS_ACCURACY_MEDIUM) text.append(" · accuracy medium");
                else if (accuracy == SensorManager.SENSOR_STATUS_ACCURACY_HIGH) text.append(" · accuracy high");
            }
            text.append("\n  Hardware range: ").append(String.format(Locale.US, "%.2f", sensor.getMaximumRange()));
            String reading = latestReadings.get(type);
            text.append("\n  Reading: ").append(reading == null ? "—" : reading);
        }
        text.append("\n\nFreshness is a software heartbeat, not a sensor accuracy guarantee.");
        text.append("\nProximity aperture is often near the earpiece/top bezel, not necessarily the camera.");
        sensorInfo.setText(text.toString());
    }

    private void renderTimeline() {
        if (timelineContainer == null) return;
        timelineContainer.removeAllViews();
        String snapshot = nativeTimelineSnapshot(now());
        int active = 0, acknowledged = 0, expired = 0, resolved = 0, cancelled = 0;
        List<String[]> entries = new ArrayList<>();
        if (snapshot != null && !snapshot.isEmpty()) {
            for (String line : snapshot.split("\\n")) {
                if (line.isEmpty()) continue;
                String[] fields = line.split("\\|", -1);
                if (fields.length != 7) continue;
                entries.add(fields);
                if ("ACTIVE".equals(fields[1])) active++;
                else if ("ACKNOWLEDGED".equals(fields[1])) acknowledged++;
                else if ("EXPIRED".equals(fields[1])) expired++;
                else if ("RESOLVED".equals(fields[1])) resolved++;
                else if ("CANCELLED".equals(fields[1])) cancelled++;
            }
        }
        TextView counts = new TextView(this);
        counts.setText("Active: " + active + "   Acknowledged: " + acknowledged
                + "   Expired / unresolved: " + expired + "   Resolved: " + resolved
                + "   Cancelled: " + cancelled);
        counts.setTextSize(14);
        timelineContainer.addView(counts);
        if (entries.isEmpty()) {
            TextView empty = new TextView(this);
            empty.setText("No local test events yet. Create an assistance request to exercise the timeline.");
            empty.setTextSize(14);
            empty.setPadding(0, dp(8), 0, dp(8));
            timelineContainer.addView(empty);
            return;
        }
        for (String[] fields : entries) {
            final long sequence;
            try { sequence = Long.parseLong(fields[0]); }
            catch (NumberFormatException ignored) { continue; }
            LinearLayout card = new LinearLayout(this);
            card.setOrientation(LinearLayout.VERTICAL);
            card.setPadding(dp(10), dp(8), dp(10), dp(8));
            TextView summary = new TextView(this);
            summary.setText(fields[6]);
            summary.setTextSize(16);
            summary.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
            card.addView(summary);
            TextView state = new TextView(this);
            String detail = fields[1];
            if ("EXPIRED".equals(fields[1])) {
                detail += " · UNRESOLVED";
            } else if ("RESOLVED".equals(fields[1])) {
                detail += " · explicitly closed locally";
            } else if ("CANCELLED".equals(fields[1])) {
                detail += " · withdrawn locally";
            }
            if (!"0".equals(fields[2])) {
                detail += " · acknowledged locally at monotonic time " + fields[2] + " ms";
            }
            if (!"0".equals(fields[3])) {
                detail += " · closed locally at monotonic time " + fields[3] + " ms";
            }
            state.setText(detail + "\nLOCAL TEST EVENT · not received from another guardian");
            state.setTextSize(12);
            card.addView(state);
            if ("ACTIVE".equals(fields[1])) {
                addButton(card, "Acknowledge locally", () -> {
                    refresh(nativeAcknowledgeTimeline(sequence, now()));
                    persistTimeline();
                    renderTimeline();
                });
            }
            boolean isAssistance = "1".equals(fields[5]);
            boolean isClosed = "RESOLVED".equals(fields[1]) || "CANCELLED".equals(fields[1]);
            if (isAssistance && !isClosed) {
                addButton(card, "Mark assistance resolved", () -> {
                    refresh(nativeResolveTimeline(sequence, now()));
                    persistTimeline();
                    renderTimeline();
                });
                addButton(card, "Cancel request", () -> {
                    refresh(nativeCancelTimeline(sequence, now()));
                    persistTimeline();
                    renderTimeline();
                });
            }
            timelineContainer.addView(card);
            android.view.View divider = new android.view.View(this);
            divider.setBackgroundColor(0xFFCCCCCC);
            timelineContainer.addView(divider, new ViewGroup.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, dp(1)));
        }
    }

    private final Runnable timelineTicker = new Runnable() {
        @Override public void run() {
            renderTimeline();
            dashboardHandler.postDelayed(this, 1000L);
        }
    };

    @Override
    public void onCreate(Bundle state) {
        super.onCreate(state);
        sensorManager = (SensorManager) getSystemService(Context.SENSOR_SERVICE);
        discoverSensors();
        restoreTimeline();
        peerStateStore = new PeerStateStore(getFilesDir());
        peerStateReady = peerStateStore.restoreOrInitialize(peerStateCodec());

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

        TextView timelineHeading = new TextView(this);
        timelineHeading.setText("LOCAL EVENT TIMELINE · FIELD TEST");
        timelineHeading.setTextSize(18);
        timelineHeading.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        timelineHeading.setPadding(0, dp(20), 0, dp(8));
        root.addView(timelineHeading);

        TextView timelineNotice = new TextView(this);
        timelineNotice.setText("Local test events are saved privately across app restarts during this device boot. A device reboot clears this test history. Squad transport and remote event delivery are not implemented.");
        timelineNotice.setTextSize(12);
        root.addView(timelineNotice);
        timelineContainer = new LinearLayout(this);
        timelineContainer.setOrientation(LinearLayout.VERTICAL);
        root.addView(timelineContainer);

        TextView peerHeading = new TextView(this);
        peerHeading.setText("SQUAD IDENTITY STORAGE · LOCAL TEST ONLY");
        peerHeading.setTextSize(18);
        peerHeading.setTypeface(Typeface.DEFAULT, Typeface.BOLD);
        peerHeading.setPadding(0, dp(20), 0, dp(8));
        root.addView(peerHeading);

        TextView peerNotice = new TextView(this);
        peerNotice.setText("Exercises app-private atomic persistence of pseudonymous peer IDs and revocation state. These controls do not authenticate, connect to, or message another device. Corrupt or unavailable storage disables squad admission without affecting the local guardian.");
        peerNotice.setTextSize(12);
        root.addView(peerNotice);

        peerStateContainer = new LinearLayout(this);
        peerStateContainer.setOrientation(LinearLayout.VERTICAL);
        root.addView(peerStateContainer);
        addButton(root, "Provision local test peer 1001", () -> {
            if (!peerStateReady) {
                feedback.setText("Squad storage unavailable; local guardian remains active.");
                return;
            }
            byte[] previous = nativeExportPeerState();
            if (previous == null) {
                peerStateReady = false;
                renderPeerState();
                feedback.setText("Peer state snapshot unavailable; squad operations disabled.");
                return;
            }
            String result = nativeProvisionLocalTestPeer(1001L);
            refresh(result);
            persistPeerState(previous);
        });
        addButton(root, "Revoke local test peer 1001", () -> {
            if (!peerStateReady) {
                feedback.setText("Squad storage unavailable; local guardian remains active.");
                return;
            }
            byte[] previous = nativeExportPeerState();
            if (previous == null) {
                peerStateReady = false;
                renderPeerState();
                feedback.setText("Peer state snapshot unavailable; squad operations disabled.");
                return;
            }
            String result = nativeRevokeLocalTestPeer(1001L, now());
            refresh(result);
            persistPeerState(previous);
        });

        addButton(root, "Simulate motion observation", () ->
                refresh(nativeSubmitMotion(0.35f, now())));
        addButton(root, "Create assistance request", () -> {
            refresh(nativeRequestAssistance(now()));
            persistTimeline();
            renderTimeline();
        });
        addButton(root, "Acknowledge latest event", () -> {
            refresh(nativeAcknowledge(now()));
            persistTimeline();
            renderTimeline();
        });
        addButton(root, "Refresh local status", () -> refresh("Status refreshed."));
        renderSensorInfo();
        setContentView(scroll);
        renderTimeline();
        renderPeerState();
        refresh(peerStateReady
                ? "Optional sensors are discovered automatically; peer lifecycle storage is ready."
                : "Peer-state storage unavailable; squad admission is disabled. Local guardian remains operational.");
    }

    @Override
    protected void onResume() {
        super.onResume();
        dashboardHandler.removeCallbacks(timelineTicker);
        dashboardHandler.postDelayed(timelineTicker, 1000L);
        if (sensorManager == null || listening) return;
        boolean registered = false;
        registrationStates.clear();
        for (int type : monitoredSensorTypes()) {
            Sensor sensor = findDefaultSensor(type);
            if (sensor == null) continue;
            // Ambient light is a responsiveness-critical channel in this field test.
            // Ask Android for the fastest available event delivery and disable batching.
            // The delay is a hint; hardware may still apply its own change threshold.
            int samplingDelayUs = type == Sensor.TYPE_LIGHT
                    ? SensorManager.SENSOR_DELAY_FASTEST : SensorManager.SENSOR_DELAY_NORMAL;
            boolean active = sensorManager.registerListener(
                    this, sensor, samplingDelayUs, 0);
            registrationStates.put(type, active);
            registered |= active;
        }
        listening = registered;
        if (sensorInfo != null) {
            renderSensorInfo();
            dashboardHandler.removeCallbacks(dashboardTicker);
            dashboardHandler.postDelayed(dashboardTicker, 250L);
        }
    }

    @Override
    protected void onPause() {
        persistTimeline();
        persistPeerState();
        dashboardHandler.removeCallbacks(dashboardTicker);
        dashboardHandler.removeCallbacks(timelineTicker);
        if (sensorManager != null) sensorManager.unregisterListener(this);
        listening = false;
        // Re-establish gravity baseline after backgrounding; the phone may have moved.
        gravityInitialized = false;
        lastAccelerometerTimestampNs = 0L;
        nativeResetOrientation();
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
                String tilt = nativeEstimateTilt(event.values[0], event.values[1], event.values[2],
                        event.timestamp);
                display = String.format(Locale.US,
                        "movement %.2f m/s² (raw total %.2f m/s²)\n%s", linearMagnitude, rawMagnitude, tilt);
                break;
            }
            case Sensor.TYPE_GYROSCOPE:
                if (event.values.length < 3) return;
                value = (float) Math.sqrt(event.values[0]*event.values[0]
                        + event.values[1]*event.values[1] + event.values[2]*event.values[2]);
                kind = 2;
                String fusion = nativeUpdateGyroscope(event.values[0], event.values[1], event.values[2], event.timestamp);
                display = String.format(Locale.US, "%.3f rad/s\n%s", value, fusion); break;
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
                Integer reportedAccuracy = sensorAccuracies.get(type);
                int accuracy = reportedAccuracy == null ? -1 : reportedAccuracy;
                display = nativeUpdateRotationVector(value,
                        (float) Math.toDegrees(orientationAngles[1]),
                        (float) Math.toDegrees(orientationAngles[2]), event.timestamp,
                        type == Sensor.TYPE_GEOMAGNETIC_ROTATION_VECTOR, accuracy);
                break;
            }
            default: return;
        }
        long eventTimestampMs = event.timestamp / 1_000_000L;
        String result = nativeSubmitPhysical(kind, value, eventTimestampMs, now());
        latestReadings.put(type, display);
        latestSampleTimesMs.put(type, eventTimestampMs);
        renderSensorInfo();
        refresh(result);
    }

    @Override
    public void onAccuracyChanged(Sensor sensor, int accuracy) {
        sensorAccuracies.put(sensor.getType(), accuracy);
        if (sensorInfo != null) renderSensorInfo();
        if (accuracy == SensorManager.SENSOR_STATUS_UNRELIABLE) {
            feedback.setText(sensorLabel(sensor.getType()) + " reported unreliable accuracy.");
        }
    }
}
