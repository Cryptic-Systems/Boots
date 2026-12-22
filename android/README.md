# Boots Field Test Android app

This installable prototype exercises the Boots C++ local sensor/event core.

## What can be tested

- Read real Android accelerometer and gyroscope observations when those sensors exist.
- Inspect sensor availability and live acceleration/angular-velocity magnitudes.
- Observe fresh/stale sensor channels in the local guardian supervisor.
- Submit a synthetic motion observation, create a local wearer-action assistance request and acknowledge it.

Sensor callbacks are consumed on the Android main thread, the same single-owner thread used by the app's button actions. Sampling uses Android's normal rate and is stopped when the activity is paused. The app requests no permissions. It does not access microphones, radios, location, medical data or networks.

This is a software integration test, not a calibrated wearable, protective product or emergency system. It does not infer falls, threats, injury or medical status.

## Build and download

GitHub Actions builds a debug APK for this branch and uploads it as the `boots-field-test-apk` artifact. Open the repository's Actions tab, select `Boots Android Field Test`, open the latest successful run for this branch, and download the artifact. Unzip it and install `app-debug.apk` on an Android device.

The APK is a test build, not a signed production release.
