# Test Boots using only GitHub and an Android phone

No local development environment is required.

## Get the app

1. Open the repository's **Actions** tab.
2. Select **Boots Android Field Test**.
3. Open the newest successful run for `boots-foundation/hybrid-squad-architecture`.
4. Under **Artifacts**, download `boots-field-test-apk`.
5. Extract the ZIP and install `app-debug.apk` on the Android phone.

The artifact is a temporary CI build retained for 14 days. If the run fails, do not install an APK from that run; report the failed run so it can be fixed.

## Physical sensor checks

- Open the app and inspect the reported accelerometer and gyroscope availability.
- Keep the app visible and gently tilt/rotate the phone. The acceleration magnitude and angular-velocity magnitude should update.
- Check the local guardian status. A phone with both sensors should show two fresh sensor channels while readings are arriving.
- Put the app in the background, wait longer than the five-second freshness window, then return. Sensor callbacks should have stopped while backgrounded; status should recover as fresh readings resume.
- On a device without a gyroscope, the app should report it as unavailable and still ingest accelerometer readings.
- Rotate/tilt slowly and normally. Do not shake, drop, strike, or use the phone in a hazardous environment to test it.

The accelerometer magnitude is normalized for the existing motion-observation contract; the gyroscope magnitude is stored in radians per second. These are raw device observations, not calibrated body-motion measurements. Sampling uses Android's normal sensor rate only while the activity is visible. The app uses no new permissions and does not read microphone, GPS, radio or medical information.

## Existing software-state checks

- **Refresh local status** should initially show `INITIALIZING` before physical readings arrive.
- **Simulate motion observation** remains available and should show a fresh synthetic channel.
- **Create assistance request** should show `ATTENTION REQUIRED` and one active advisory event.
- **Acknowledge latest event** should clear the active event count.
- Wait for all sensor freshness to expire and refresh. The status should become `DEGRADED`, not claim that the wearer is unsafe.

No network or squad sharing is implemented. The app does not detect falls, threats, injuries or medical conditions; it is not a protective device, medical monitor, emergency service or field-ready system.

## Send test feedback

Report the phone model and Android version, whether each sensor is reported available, the observed values/status, the exact test sequence and any error text. Do not send personal or sensitive information.
