# Sensor architecture

Platform adapters translate raw device readings into the versioned, validated `SensorObservation` contract. The current observation model covers motion, angular velocity, magnetic field, barometric pressure, ambient light, proximity, ambient temperature, relative humidity, water contact and sensor health.

`SensorCapabilityRegistry` is separate from the observation estimator. It tracks up to 32 independently identified physical or external sources, including capability kind, source identity, state (unsupported, available, disconnected or faulted), sampling metadata, range and last-sample health. Multiple devices may expose the same capability kind. Registry storage is fixed-capacity and allocation-free.

The local observation estimator accepts up to 48 source/category streams and publishes a latest-value snapshot across ten observation categories. A missing sensor is not represented by a fabricated zero reading. Platform adapters must include monotonic timestamps, per-source sequence numbers, units, confidence and quality.

The estimator and registry are single-owner components. Hardware callbacks must hand data to the owner through a bounded queue before mutation; do not call them concurrently. External wearable, environmental and equipment sensors can be added through platform adapters without changing the core's device assumptions.

The Android field-test app currently reads available Android accelerometer, gyroscope, magnetometer, pressure, light, proximity, ambient-temperature and relative-humidity sensors. Actual availability depends on the handset. Android sensor values are not calibrated body measurements.

No physiological/medical measurements, diagnoses or safety-critical decisions are introduced by this module. Observations are data, not commands. Sensor availability does not prove a protective capability.


`GravityTiltEstimator` derives pitch and roll from the accelerometer gravity vector only when the acceleration magnitude and dynamic residual remain gravity-like. It publishes confidence and an explicit validity state; dynamic motion, implausible acceleration and stale sample gaps suppress usable tilt. This is an orientation estimate, not a fall or incapacitation detector. Rotation-vector orientation remains a separate fused sensor source.
