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


## 1.0.0 — wearer-state context (advisory only)

The native local guardian now maintains a bounded, timestamped motion-observation window and combines it with accelerometer capability/freshness and the current orientation-quality estimate. The status panel reports:

- **INITIALIZING:** there is not yet enough motion history.
- **MOVEMENT OBSERVED:** movement is present, or the quiet interval has not yet lasted long enough to justify a check.
- **NO MOTION OBSERVED:** a continuous, fresh accelerometer stream has remained below the conservative motion threshold for at least 30 seconds.
- **SENSOR DATA UNRELIABLE:** the accelerometer is unavailable, its samples are stale, observation continuity is broken, or sample confidence is too low.

A 30-second no-motion context sets **Human verification suggested: YES**. This is a prompt for a person to check context, not an automatically published emergency event, diagnosis, fall detector or declaration that the wearer is incapacitated. The app also shows the no-motion interval, observation duration, motion confidence and orientation confidence. A movement sample resets the quiet interval immediately. A gap longer than five seconds breaks continuity and prevents an old quiet interval from triggering a suggestion.

Test it by keeping the phone still while the app is visible and accelerometer samples remain fresh, then move it and confirm the no-motion interval resets. Background the app or interrupt sensor delivery and confirm the context becomes unreliable rather than extending the stillness interval. Test again with orientation confidence degraded: the orientation limitation should be shown separately and should not make a healthy accelerometer stream disappear. Your phone does not need a gyroscope or either rotation-vector sensor for this feature.

Stillness can reflect rest, sleep, deliberate concealment, device removal, a stationary device, sensor obstruction or failure, or many other benign conditions. A chest-mounted phone is not guaranteed to move exactly like its wearer. This context cannot distinguish those cases. It must never be interpreted as proof of incapacitation or used for autonomous action. The prototype remains a software test app, not protective equipment or an emergency system.


## 1.1.0 — local-first contextual awareness

The status panel now summarizes environmental observation coverage, sensor/equipment availability, stale sensor samples and squad-context availability.

- **Environment:** shows how many monitored environmental channels have fresh readings and how many known readings are stale. A reading is displayed as an observation, not automatically classified as a hazard.
- **Water contact:** shows OBSERVED only when a fresh positive water-contact observation exists, NOT OBSERVED only when a fresh negative observation exists, and NO FRESH READING when no current observation is available. The current phone prototype does not have a water-contact sensor, so it should normally show NO FRESH READING.
- **Equipment:** summarizes registered sensors as available, disconnected or faulted, and separately counts available sensors whose last sample is stale. Unsupported hardware is not treated as a fault.
- **Squad context:** currently reports LOCAL ONLY. The data contract can accept a future adapter's already-authenticated, authorized and freshness-checked advisory summary, but no radio transport or peer pairing is implemented by this milestone.
- **Offline behavior:** local observations and wearer-state reporting continue without a network. Peer data is advisory only and cannot change local protective limits or trigger remote control.

A missing sensor or absent reading is unknown, not evidence that an environmental condition is absent. Environmental readings are raw context; this milestone does not infer heat injury, drowning, contamination, threat, or any other diagnosis or hazard. Squad conflicts, rejected messages or loss of fresh peer data downgrade only the squad-context label and do not disable the local guardian.

The new native tests cover fresh/stale environmental coverage, equipment health, offline operation, fresh peer advisories, conflicting reports and rejected/stale peer context.


## 1.4.0 — wearer-facing local event timeline

The Android field-test screen now includes a **LOCAL EVENT TIMELINE** beneath the local guardian status.

- Use **Create assistance request** to add a local test event. The event appears with a readable summary and ACTIVE state.
- Select **Acknowledge locally** on an active row. It changes to ACKNOWLEDGED and displays the local monotonic acknowledgement timestamp.
- Active, acknowledged and expired totals are shown separately. The timeline refreshes once per second so the 60-second test event visibly becomes EXPIRED without requiring a manual refresh.
- Expired events remain visible in bounded history and cannot be acknowledged. Acknowledgement is local-only and does not mean the request was resolved.
- Every row is labelled **LOCAL TEST EVENT**. This screen currently displays locally generated test events only; no squad transport, remote event delivery, peer identity verification or squad connection is implemented.
- The timeline remains in the local guardian process and does not change sensor policy or the independent offline status path.

This is a UI/integration test of the timeline contract, not a squad communications test or an operational assistance system.


## 1.5.0 — durable local event timeline

The Android field-test app now persists the bounded 64-entry local event timeline in app-private storage using Android `AtomicFile`. The native core provides a versioned archive codec and strict validation; the Java shell is a minimal storage adapter. The archive is rewritten after event creation/acknowledgement and when the activity pauses. AtomicFile backup recovery protects the previous complete archive if a write is interrupted.

### Verify process-restart persistence

1. Install the 1.5.0 APK and open Boots Field Test.
2. Create at least two assistance requests.
3. Acknowledge one while it is still active; leave the other active.
4. Force-stop Boots Field Test through Android Settings (do not clear app data), then reopen it.
5. Confirm both timeline entries return with their previous states and the acknowledged timestamp.
6. Wait for the remaining active entry to reach its 60-second expiry. Confirm it becomes EXPIRED while the earlier acknowledgement remains visible.
7. Create another event and acknowledge it. Confirm the sequence continues rather than colliding with restored entries.
8. Repeat a force-stop/reopen and confirm the latest state remains.

The archive is private to the app and contains only the bounded local test-event fields already displayed in the timeline. It does not store sensor streams, location, audio, biometrics, account identifiers or squad communications. Android backup is disabled for this prototype.

### Clock and recovery policy

Event timestamps use Android elapsed-realtime milliseconds. A stable Android boot-session marker (`Settings.Global.BOOT_COUNT`) is stored alongside the archive. If the marker is unavailable, differs after a device reboot, or the archive fails schema/record validation, the app fails closed and starts with an empty timeline rather than reviving events with invalid ages. **This milestone preserves history across process/activity restarts within the same device boot; it deliberately does not preserve it across a device reboot.**

Writes use AtomicFile and a 64 KiB read limit. Truncated, oversized, malformed, duplicate, unsupported-version, over-capacity and wrong-session archives are rejected without partially restoring native state. If restoration fails, the invalid archive is discarded; local guardian operation remains available. Storage errors do not block the local guardian, though the latest in-memory changes may not survive a process death if the save itself fails.

This remains a local field-test timeline only. No squad transport, remote event delivery, peer identity verification, operational assistance workflow or protective capability is introduced.


## 1.6.0 — assistance acknowledgement and closure lifecycle

The local timeline now keeps acknowledgement separate from request closure:

- **ACTIVE:** the request is awaiting acknowledgement.
- **ACKNOWLEDGED:** a local guardian has acknowledged it, but it has not expired.
- **EXPIRED · UNRESOLVED:** the original validity period ended without explicit closure. This remains visible in history; expiry is not resolution.
- **RESOLVED:** a person explicitly records that assistance was provided. This is a local assertion, not independently verified.
- **CANCELLED:** a person explicitly withdraws the request (for example, a duplicate or false alarm).

Acknowledgement metadata remains visible after expiry and after later resolution/cancellation. Expired unresolved assistance requests can still be explicitly resolved or cancelled. These actions are local-only in this prototype; they do not notify another device or prove that assistance reached the wearer. Only assistance-request entries expose these closure actions.

### Verify assistance lifecycle

1. Create two assistance requests.
2. Acknowledge one and leave the other active.
3. Wait for both validity periods to end. Confirm both become **EXPIRED · UNRESOLVED**; the acknowledged request must retain its acknowledgement timestamp.
4. On one expired request, select **Mark assistance resolved**. Confirm it becomes **RESOLVED** and retains its prior acknowledgement metadata.
5. On the other expired request, select **Cancel request**. Confirm it becomes **CANCELLED**.
6. Force-stop the app through Android Settings and reopen it. Confirm both closure states and timestamps survive.
7. Create another request and confirm sequence numbers continue without collision.
8. Optionally resolve a still-active request and confirm acknowledgement is not required before explicit closure.

Archive schema version 2 stores closure timestamps and the local closing guardian identifier. Version 1 archives are migrated on read, preserving existing events and acknowledgement metadata. Storage remains app-private and atomic. This is a local prototype workflow, not a verified assistance-dispatch or emergency-response service.


## 1.7.0 — durable squad peer-state storage (local test only)

The Android Field Test app now connects the native peer lifecycle registry and archive codec to an app-private AtomicFile store. The file is bounded to the exact 284-byte maximum archive size. It contains only pseudonymous peer IDs, revocation flags and session-epoch high-water marks; it never stores keys, credentials, authenticated sessions, sensor data or location.

### Verify peer persistence across force-stop

1. Install the 1.7.0 APK over the existing Field Test app without clearing data.
2. Open **SQUAD IDENTITY STORAGE · LOCAL TEST ONLY**. Confirm it reports **READY**.
3. Select **Provision local test peer 1001**. Confirm the peer appears as **PROVISIONED**.
4. Force-stop the app through Android Settings (do not clear app data), then reopen it.
5. Confirm peer 1001 still appears as **PROVISIONED**.
6. Select **Revoke local test peer 1001**. Confirm it appears as **REVOKED**.
7. Force-stop and reopen again. Confirm peer 1001 remains **REVOKED**.
8. Select **Provision local test peer 1001** again. Confirm it becomes **PROVISIONED** only after that explicit local action.
9. Repeat force-stop/reopen and confirm the state remains PROVISIONED.

These controls exercise local persistence only. They do not create a live peer connection, authenticate a remote identity, exchange messages, or prove transport security. Epoch replay behavior is covered by native tests; the current Android UI does not establish authenticated sessions or increment epochs.

### Storage failure behavior

- Reads are bounded to 284 bytes. The native decoder validates the complete versioned archive, exact length, checksum, flags and peer identities before replacing live state.
- Android AtomicFile.openRead() performs backup recovery after interrupted writes. Writes use startWrite / finishWrite; failed writes call failWrite.
- A malformed, truncated, oversized or unreadable existing archive is not overwritten automatically. Squad peer operations remain disabled and the independent local guardian continues to run.
- If a peer-state save fails after a local test mutation, the in-memory mutation is rolled back to the last exported snapshot and squad operations are disabled for that process. The UI reports that the change was not confirmed.
- The archive checksum detects accidental corruption; it is not a cryptographic integrity mechanism. App-private storage is not a substitute for secure key storage or a reviewed security design.

This is still a field-test persistence adapter, not production squad security. No transport, pairing, cryptography, remote revocation delivery or admission-gate integration is enabled.
