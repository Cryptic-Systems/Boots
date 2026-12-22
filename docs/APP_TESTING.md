# Test Boots using only GitHub and an Android phone

No local development environment is required.

## Get the app

1. Open the repository's **Actions** tab.
2. Select **Boots Android Field Test**.
3. Open the newest successful run for `boots-foundation/hybrid-squad-architecture`.
4. Under **Artifacts**, download `boots-field-test-apk`.
5. Extract the ZIP and install `app-debug.apk` on the Android phone.

The artifact is a temporary CI build retained for 14 days. If the run fails, do not install an APK from that run.

## Physical sensor checks

Version 0.3.0 discovers and samples supported Android sensors when present:
- Accelerometer — normalized acceleration magnitude.
- Gyroscope — angular-velocity magnitude in radians/second.
- Magnetometer — magnetic-field magnitude in microtesla.
- Barometer — ambient pressure in hectopascals.
- Ambient light — illuminance in lux.
- Proximity — proximity distance in centimetres (some devices report only near/far).
- Ambient temperature — degrees Celsius.
- Relative humidity — percent.

The app lists detected sensors by hardware-reported name. Unsupported sensors are omitted from the list and do not block operation. Not all Android devices expose every sensor; a proximity sensor may report a binary near/far value, and not every device has a true ambient temperature or humidity sensor. Values are raw device observations, not calibrated body or environmental measurements.

1. Open the app and note which sensors are detected.
2. Gently tilt and rotate the phone; acceleration, gyro and magnetometer readings should update if those sensors exist.
3. Cover/uncover the proximity sensor and change room lighting to observe corresponding readings if supported.
4. Observe pressure/temperature/humidity values only when those sensors are physically present.
5. Put the app in the background, wait longer than the five-second freshness window, then return. Sampling should resume while visible.
6. On your current phone, the accelerometer remains sufficient for continued testing; missing gyroscope or environmental sensors are not failures.

Sampling uses Android's normal rate only while the activity is visible. No new permissions are requested. The app does not read microphone, GPS, radio or physiological/medical information. External sensor adapters are represented by the platform-neutral capability registry; external hardware drivers and transport integration remain future work.

## Existing software-state checks

- **Refresh local status** should initially show `INITIALIZING` before physical readings arrive.
- **Simulate motion observation** remains available and should show a fresh synthetic channel.
- **Create assistance request** should show `ATTENTION REQUIRED` and one active advisory event.
- **Acknowledge latest event** should clear the active event count.
- Wait for all sensor freshness to expire and refresh. The status should become `DEGRADED`, not claim that the wearer is unsafe.

No network or squad sharing is implemented. The app does not detect falls, threats, injuries or medical conditions; it is not a protective device, medical monitor, emergency service or field-ready system.

## Send test feedback

Report the phone model and Android version, detected sensor list, observed values/status, exact test sequence and any error text. Do not send personal or sensitive information.
