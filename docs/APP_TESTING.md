# Test Boots using only GitHub and an Android phone

No local development environment is required.

## Get the app

1. Open the repository's **Actions** tab.
2. Select **Boots Android Field Test**.
3. Open the newest successful run for `boots-foundation/hybrid-squad-architecture`.
4. Under **Artifacts**, download `boots-field-test-apk`.
5. Extract the ZIP and install `app-debug.apk` on the Android phone.

The artifact is a temporary CI build retained for 14 days. If the run fails, do not install an APK from that run.

## Physical sensor checks (0.9.0 confidence-aware 3D orientation)

The app discovers supported Android sensors and shows a capability dashboard for all monitored types. Each entry distinguishes unsupported, available-but-waiting, fresh, stale, and listener-inactive states. It also displays last-sample age, Android-reported accuracy when available, maximum range (manufacturer/vendor labels are intentionally omitted from the dashboard), and latest reading. Missing sensors are optional and do not block operation. Freshness is only a software heartbeat; it is not a calibration or accuracy guarantee.

- **Accelerometer:** Boots always attempts a pitch/roll estimate from the low-pass gravity vector when readings are plausible. Accelerometer-only devices show an explicitly labelled estimate with lower confidence. Dynamic movement does not hide the angle; it changes the quality to DEGRADED and reduces confidence. A steady phone at constant velocity is suitable for gravity-based tilt, but sustained acceleration can fool an accelerometer.
- **Gyroscope:** angular-velocity samples are integrated for short-term tilt tracking; the accelerometer corrects accumulated gyro drift. When both are fresh, Boots shows `ACCEL + GYRO FUSED`, confidence and disagreement. Gyroscopes are not universally more accurate: they respond well to rotation but drift, while accelerometers provide a gravity reference but are disturbed by linear acceleration. Rotation-vector agreement does not add confidence because Android's fused sensor may reuse the same physical sensors; a large disagreement instead reduces confidence.
- **Linear acceleration:** Android fused vector magnitude in m/s², if present; distinct from the existing gravity-compensated fallback.
- **Gravity:** Android gravity-vector magnitude in m/s², if present; normally near 9.8 m/s² on Earth.
- **Orientation (0.9.0):** rotation-vector sensors now feed a native full 3D orientation cross-check and display heading, pitch, roll, source type, source confidence and disagreement with the accelerometer/gyro tilt estimate. The ordinary rotation vector is platform-fused; the geomagnetic rotation vector may work without a gyroscope. Heading is referenced to the device's geomagnetic frame, not guaranteed true north; calibration and nearby magnetic interference affect it. If rotation-vector hardware is absent, accelerometer-only pitch/roll remains available.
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
3. Slowly tilt the phone while keeping its position nearly fixed. Watch pitch/roll, source label and confidence.
4. Move or shake the phone briskly. The angle should remain visible but its quality/confidence should degrade; stop and hold still to observe recovery.
5. If a gyroscope is available, rotate the phone gently and compare the fused estimate with the accelerometer-only estimate. The gyro should track quick rotations while the accelerometer corrects longer-term drift.
6. If a rotation-vector sensor is available, rotate the phone through yaw, pitch and roll. Check that its 3D heading/pitch/roll line updates and reports the source confidence and cross-check disagreement. Geomagnetic rotation-vector hardware may be available even without a gyroscope.
7. If the rotation-vector result strongly disagrees with the accelerometer/gyro tilt, the tilt estimate should be marked DEGRADED and confidence reduced; agreement must not inflate confidence because the sensors may share inputs.
8. A sustained gentle acceleration can still fool an accelerometer; compare source disagreement and confidence rather than treating any angle as certain.
9. Do not interpret these readings as calibrated body posture or fall detection.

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

No network or squad sharing is implemented. Orientation is an estimate, not proof of body posture, fall or incapacitation. Agreement between accelerometer and gyroscope can improve orientation confidence, but they may share the same device, mount and failure conditions; it is not independent proof of a person's condition. Lack of movement can also mean rest, concealment, device removal or sensor failure. Boots must not label a person incapacitated from silence or stillness alone. Any future welfare alert should say that no expected movement was observed and request a human check, not make a medical determination. Chest mounting, alignment and device movement introduce uncertainty. This prototype is not a protective device, medical monitor, emergency service or field-ready system.

## Send test feedback

Report the phone model and Android version, detected sensor list, stationary and moving acceleration, gravity and linear-acceleration readings if present, orientation response if present, proximity FAR/NEAR behavior, capability dashboard states, last-sample ages, accuracy indicators, fresh/stale channel counts, test sequence and errors. Do not send personal or sensitive information.
