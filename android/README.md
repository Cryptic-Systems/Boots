# Boots Field Test Android app

This is the first installable test surface for the Boots C++ local sensor/event core.
It is a prototype simulator, not a protective product.

## What can be tested

- Submit a synthetic motion observation to the same C++ sensor estimator used by host tests.
- Create a local wearer-action assistance-request event.
- Acknowledge the latest event.
- Observe the local supervisor status and event counts.

The app uses Android's monotonic elapsed-realtime clock. It requests no permissions and
does not access physical sensors, microphones, radios, location, medical data or networks.
All displayed observations are synthetic. It does not provide emergency response or
certified protection.

## Build and download

GitHub Actions builds a debug APK for this branch and uploads it as the
`boots-field-test-apk` artifact. Open the repository's Actions tab, select
`Boots Android Field Test`, open the latest successful run for this branch, and
download the artifact. Unzip it and install `app-debug.apk` on an Android device
(allow installation from the browser/file manager if Android prompts).

The APK is a test build, not a signed production release.
