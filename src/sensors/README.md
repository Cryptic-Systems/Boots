# Sensor architecture

Platform adapters translate raw device readings into the versioned, validated `SensorObservation` contract. The current observation model covers motion, angular velocity, magnetic field, barometric pressure, ambient light, proximity, ambient temperature, relative humidity, water contact and sensor health.

`SensorCapabilityRegistry` is separate from the observation estimator. It tracks up to 32 independently identified physical or external sources, including capability kind, source identity, state (unsupported, available, disconnected or faulted), sampling metadata, range and last-sample health. Multiple devices may expose the same capability kind. Registry storage is fixed-capacity and allocation-free.

The local observation estimator accepts up to 48 source/category streams and publishes a latest-value snapshot across ten observation categories. A missing sensor is not represented by a fabricated zero reading. Platform adapters must include monotonic timestamps, per-source sequence numbers, units, confidence and quality.

The estimator and registry are single-owner components. Hardware callbacks must hand data to the owner through a bounded queue before mutation; do not call them concurrently. External wearable, environmental and equipment sensors can be added through platform adapters without changing the core's device assumptions.

The Android field-test app currently reads available Android accelerometer, gyroscope, magnetometer, pressure, light, proximity, ambient-temperature and relative-humidity sensors. Actual availability depends on the handset. Android sensor values are not calibrated body measurements.

No physiological/medical measurements, diagnoses or safety-critical decisions are introduced by this module. Observations are data, not commands. Sensor availability does not prove a protective capability.


`AdaptiveOrientationEstimator` adapts to sensor availability. On a low-end device it derives pitch/roll from the accelerometer gravity vector and still publishes a visible estimate with explicitly lower confidence. Dynamic acceleration, implausible magnitude and stale samples reduce quality/confidence rather than silently presenting a certain angle. When a gyroscope is available, short-term angular velocity is integrated and accelerometer tilt corrects long-term drift; source disagreement is exposed. A gyro is not categorically more accurate: it drifts, while accelerometers are sensitive to linear acceleration. Android rotation-vector and geomagnetic-rotation-vector streams now provide heading, pitch and roll as a platform-fused 3D orientation source. The estimator compares its pitch/roll against the accelerometer/gyro estimate. Because Android may derive the rotation vector from the same physical sensors, agreement never adds confidence; strong disagreement reduces confidence and degrades quality. Rotation-vector-only devices can still display a platform estimate with a separate, source-specific confidence. Its heading is not guaranteed true north.

Orientation confidence is not a probability that a person has fallen or is incapacitated. Accelerometer and gyroscope measurements may share a package, mount and failure modes, so agreement is not fully independent evidence. Stillness alone cannot distinguish sleep, deliberate hiding, device removal, sensor failure or incapacity. Any future welfare feature should report an observed no-motion interval and request human verification, not diagnose or declare incapacitation.


## Wearer-state context

`guardian::WearerStateEstimator` keeps a fixed-size scalar history summary (no unbounded sample buffer) for normalized motion observations. It only reports observed context: initializing, movement observed, quiet observed, no motion observed, or sensor data unreliable. A no-motion interval is eligible for a human-verification suggestion only after at least 30 seconds of continuous, fresh accelerometer observations with adequate sample confidence. A sample gap greater than five seconds resets continuity; stale or unavailable accelerometer capability prevents a suggestion. Movement immediately resets the quiet interval.

Orientation quality/confidence is carried alongside the motion context, not treated as proof of body posture and not used to inflate motion confidence. Gyroscope and rotation-vector hardware remain optional. The estimator does not infer sleep, concealment, device removal, injury, fall or incapacity, and does not automatically publish an assistance event. Stillness is never a diagnosis or proof of incapacitation; the only possible outcome is a human-verification suggestion that requires contextual judgment. This remains advisory local state, not a command or safety-critical decision.
