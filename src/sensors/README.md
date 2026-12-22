# Sensor observation module

Platform adapters translate raw device readings into the versioned, validated `SensorObservation` contract. They must include monotonic timestamps, per-sensor sequence numbers, units, confidence and quality. Adapters must not make medical diagnoses or bypass local policy. Hand off data to the single-owner estimator through a bounded queue; do not call it concurrently from hardware callbacks.
