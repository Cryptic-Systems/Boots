# Test Boots using only GitHub and an Android phone

No local development environment is required.

## Get the app

1. Open the repository's **Actions** tab.
2. Select **Boots Android Field Test**.
3. Open the newest run for `boots-foundation/hybrid-squad-architecture`.
4. Wait until the run is successful.
5. Under **Artifacts**, download `boots-field-test-apk`.
6. Extract the ZIP and install `app-debug.apk` on the Android phone.

The artifact is a temporary CI build and is retained for 14 days. If the run fails, do not install an APK from that run; report the failed run so it can be fixed.

## In-app checks

- **Refresh local status** should initially show `INITIALIZING`.
- **Simulate motion observation** should change the local state to `LOCAL READY` and show one fresh channel.
- **Create assistance request** should show `ATTENTION REQUIRED` and one active advisory event.
- **Acknowledge latest event** should clear the active alert count and return the state to the sensor-derived status.
- Wait for sensor freshness to expire and refresh. The status should become `DEGRADED`, not claim that the wearer is unsafe.

The app uses synthetic motion data. It currently requests no permissions and reads no physical sensors, microphone, GPS, radio or medical information. No network or squad sharing is implemented. This app tests the software state machine only; it is not a protective device, medical monitor, emergency service or field-ready system.

## Send test feedback

Report the phone model and Android version, the exact button sequence, what the screen displayed, and any error text. Do not send personal or sensitive information.
