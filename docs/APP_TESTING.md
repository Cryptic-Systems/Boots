# Test Boots using only GitHub and an Android phone

No local development environment is required.

## Get the app

1. Open the repository's **Actions** tab.
2. Select **Boots Android Field Test**.
3. Open the newest successful run for `boots-foundation/hybrid-squad-architecture`.
4. Under **Artifacts**, download `boots-field-test-apk`.
5. Extract the ZIP and install `app-debug.apk` on the Android phone.

The artifact is a temporary CI build retained for 14 days. If the run fails, do not install an APK from that run.

## Physical sensor checks (0.6.0)

The app discovers supported Android sensors and shows a capability dashboard for all monitored types. Each entry distinguishes unsupported, available-but-waiting, fresh, stale, and listener-inactive states. It also displays last-sample age, Android-reported accuracy when available, maximum range (manufacturer/vendor labels are intentionally omitted from the dashboard), and latest reading. Missing sensors are optional and do not block operation. Freshness is only a software heartbeat; it is not a calibration or accuracy guarantee.

- **Accelerometer:** the primary movement value is now gravity-compensated linear acceleration in m/s². The raw total magnitude is also shown for comparison. A stationary phone should settle near zero movement; picking it up or shaking it should create visible peaks. A slow tilt may produce only a brief response because tilt alone is orientation, not translation.
- **Gyroscope:** angular-velocity magnitude in rad/s, if present.
- **Linear acceleration:** Android fused vector magnitude in m/s², if present; distinct from the existing gravity-compensated fallback.
- **Gravity:** Android gravity-vector magnitude in m/s², if present; normally near 9.8 m/s² on Earth.
- **Orientation:** heading, pitch and roll from rotation-vector sensors. Heading is magnetic rather than true-north referenced; calibration and nearby magnetic interference affect it. Geomagnetic rotation may be available without a gyroscope.
- **Magnetometer:** magnetic-field magnitude in µT, if present.
- **Barometer:** pressure in hPa, if present.
- **Ambient light:** illuminance in lux, if present. The sensor is a separate component and may not sit directly behind the front camera lens.
- **Proximity:** explicit NEAR/FAR label plus distance and sensor maximum range. Some phones expose a binary near/far sensor rather than a precise distance.
- **Ambient temperature / relative humidity:** raw readings only, if present.

### Proximity test

1. Keep the app open and watch the **Live readings** section.
2. Slowly move a finger across the top edge of the phone, especially around the earpiece/top bezel. Do not assume the proximity sensor is behind the camera.
3. Watch for the label to change between **FAR** and **NEAR**. Remove your finger and check that it returns to FAR.
4. If it never changes, note the sensor name, reported maximum range, and displayed value. Some devices place the sensor under the display or use a different aperture.

### Motion test

1. Put the phone on a stable table for 10 seconds. Movement should settle close to 0 m/s², with small residual noise possible.
2. Pick it up, translate it briskly, and set it down. The movement value should show clear peaks.
3. Slowly tilt the phone while keeping its position nearly fixed. The gravity-compensated movement value may respond briefly, then settle. The raw total should remain around 9.8 m/s².
4. Do not interpret these readings as calibrated body-motion or fall detection.

### Capability dashboard and freshness

The dashboard updates as samples arrive. Motion/gravity channels use a 5-second freshness window; orientation and magnetic-field channels use 15 seconds; most on-change environmental channels use 120 seconds. Ambient light is intentionally different: it uses a 5-second freshness window so an old illuminated-room value is not presented as current after the phone enters darkness. Android accuracy callbacks are displayed separately from freshness. Unsupported sensors remain explicitly listed rather than disappearing from the dashboard.

### Fresh-channel behavior

The ambient-light listener requests Android's fastest available event delivery with sensor batching disabled. This is a request to the Android sensor framework, not a guarantee that the hardware will sample continuously: the sensor may still apply a hardware change threshold. The dashboard's 250 ms heartbeat only updates the displayed sample age; it never fabricates readings. If light does not produce a new event, its last value remains visible but becomes STALE after five seconds. Other on-change channels retain their longer quiet-period allowance. No new permissions are requested. The app does not read microphone, GPS, radio or physiological/medical information.

## Existing software-state checks

- **Refresh local status** should initially show `INITIALIZING` before physical readings arrive.
- **Simulate motion observation** remains available and should show a fresh synthetic channel.
- **Create assistance request** should show `ATTENTION REQUIRED` and one active advisory event.
- **Acknowledge latest event** should clear the active event count.
- Wait for motion sensors to stop updating and refresh. The status may become `DEGRADED`; stable on-change environmental readings should not expire after only five seconds.

No network or squad sharing is implemented. The app does not detect falls, threats, injuries or medical conditions; it is not a protective device, medical monitor, emergency service or field-ready system.

## Send test feedback

Report the phone model and Android version, detected sensor list, stationary and moving acceleration, gravity and linear-acceleration readings if present, orientation response if present, proximity FAR/NEAR behavior, capability dashboard states, last-sample ages, accuracy indicators, fresh/stale channel counts, test sequence and errors. Do not send personal or sensitive information.
