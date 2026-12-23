#include <jni.h>

#include "events/local_event.h"
#include "guardian/supervisor.h"
#include "sensors/observation.h"
#include "sensors/adaptive_orientation_estimator.h"
#include "guardian/wearer_state_estimator.h"
#include "guardian/contextual_awareness.h"
#include "sensors/capability_registry.h"
#include "squad/event_timeline.h"
#include "squad/event_timeline_archive.h"
#include "squad/peer_session.h"
#include "squad/peer_state_archive.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <string>
#include <sstream>
#include <iomanip>

namespace {
boots::sensors::LocalStateEstimator g_sensors;
boots::sensors::AdaptiveOrientationEstimator g_orientation_estimator;
boots::guardian::WearerStateEstimator g_wearer_state;
boots::guardian::ContextualAwareness g_contextual_awareness;
boots::sensors::SensorCapabilityRegistry g_capabilities;
boots::events::LocalEventLedger g_events;
boots::squad::SquadEventTimeline g_squad_timeline;
boots::squad::PeerSessionRegistry g_peer_sessions;
bool g_peer_state_initialized = false;
std::uint64_t g_timeline_sequence = 0;
constexpr std::uint64_t kLocalGuardianId = 1;
struct LocalTimelineLink { bool occupied{false}; std::uint64_t sequence{0}; std::uint64_t local_event_id{0}; };
std::array<LocalTimelineLink, boots::squad::SquadEventTimeline::kCapacity> g_timeline_links{};
std::uint64_t g_motion_sequence = 0;
std::uint64_t g_accelerometer_sequence = 0;
std::uint64_t g_gyroscope_sequence = 0;
std::uint64_t g_other_sequences[9]{};
std::uint64_t g_event_sequence = 0;
std::uint64_t g_active_event_id = 0;

jstring to_java(JNIEnv* env, const std::string& value) {
  return env->NewStringUTF(value.c_str());
}

void record_capability_for_sample(int sensor_kind, std::uint64_t timestamp_ms) {
  using boots::sensors::CapabilityKind;
  std::uint32_t sensor_id = 0;
  CapabilityKind capability_kind = CapabilityKind::accelerometer;
  switch (sensor_kind) {
    case 1: sensor_id = 10; capability_kind = CapabilityKind::accelerometer; break;
    case 2: sensor_id = 11; capability_kind = CapabilityKind::gyroscope; break;
    case 3: sensor_id = 12; capability_kind = CapabilityKind::magnetometer; break;
    case 4: sensor_id = 13; capability_kind = CapabilityKind::barometer; break;
    case 5: sensor_id = 14; capability_kind = CapabilityKind::ambient_light; break;
    case 6: sensor_id = 15; capability_kind = CapabilityKind::proximity; break;
    case 7: sensor_id = 16; capability_kind = CapabilityKind::ambient_temperature; break;
    case 8: sensor_id = 17; capability_kind = CapabilityKind::relative_humidity; break;
    case 11: sensor_id = 20; capability_kind = CapabilityKind::rotation_vector; break;
    default: return; // Virtual linear-acceleration/gravity channels are not separate hardware capabilities.
  }
  static bool registered[32]{};
  if (!registered[sensor_id]) {
    boots::sensors::SensorCapability capability{};
    capability.sensor_id = sensor_id;
    capability.source_id = 1;
    capability.kind = capability_kind;
    capability.state = boots::sensors::CapabilityState::available;
    if (g_capabilities.register_sensor(capability) != boots::sensors::CapabilityResult::accepted)
      return;
    registered[sensor_id] = true;
  }
  g_capabilities.record_sample(sensor_id, timestamp_ms);
}

std::string state_name(boots::guardian::OperatingState state) {
  using boots::guardian::OperatingState;
  switch (state) {
    case OperatingState::initializing: return "INITIALIZING";
    case OperatingState::local_ready: return "LOCAL READY";
    case OperatingState::degraded: return "DEGRADED";
    case OperatingState::attention_required: return "ATTENTION REQUIRED";
  }
  return "UNKNOWN";
}
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeStatus(JNIEnv* env, jclass, jlong supplied_now) {
  const auto now = static_cast<std::uint64_t>(supplied_now);
  const auto sensor_snapshot = g_sensors.snapshot(now, 5000);
  const auto status = boots::guardian::evaluate(sensor_snapshot, g_events, now);
  const auto orientation = g_orientation_estimator.snapshot(now * 1000000ULL);
  const auto capability_snapshot = g_capabilities.snapshot();
  const auto wearer = g_wearer_state.snapshot(now, capability_snapshot, orientation);
  const boots::guardian::SquadAdvisoryInput squad_input{}; // Offline by default; transport is optional.
  const auto context = g_contextual_awareness.snapshot(sensor_snapshot, capability_snapshot, squad_input, now);
  const char* wearer_context = "INITIALIZING";
  switch (wearer.motion_context) {
    case boots::guardian::WearerMotionContext::initializing: wearer_context = "INITIALIZING"; break;
    case boots::guardian::WearerMotionContext::movement_observed: wearer_context = "MOVEMENT OBSERVED"; break;
    case boots::guardian::WearerMotionContext::quiet_observed: wearer_context = "QUIET OBSERVED"; break;
    case boots::guardian::WearerMotionContext::no_motion_observed: wearer_context = "NO MOTION OBSERVED"; break;
    case boots::guardian::WearerMotionContext::sensor_data_unreliable: wearer_context = "SENSOR DATA UNRELIABLE"; break;
  }
  const auto text = std::string("LOCAL GUARDIAN: ") + state_name(status.state) +
      "\nFresh sensor channels: " + std::to_string(status.fresh_sensor_channels) +
      "\nStale sensor channels: " + std::to_string(status.stale_sensor_channels) +
      "\nActive advisory events: " + std::to_string(status.active_events) +
      "\nAcknowledged events: " + std::to_string(status.acknowledged_events) +
      "\nWEARER CONTEXT: " + wearer_context +
      "\nMotion observation duration: " + std::to_string(wearer.observation_duration_ms) + " ms" +
      "\nNo-motion interval: " + std::to_string(wearer.no_motion_duration_ms) + " ms" +
      "\nMotion confidence: " + std::to_string(wearer.motion_confidence) +
      "\nOrientation confidence: " + std::to_string(wearer.orientation_confidence) +
      "\nHuman verification suggested: " + (wearer.human_verification_suggested ? "YES" : "NO") +
      "\nStillness is not incapacitation." +
      "\nENVIRONMENT: " + std::to_string(context.environmental_channels_fresh) + "/" +
          std::to_string(context.environmental_channels_present) + " fresh channels" +
      " (" + std::to_string(context.environmental_channels_stale) + " stale)" +
      "\nWater contact: " + (context.water_contact_sample_fresh ? (context.water_contact_observed ? "OBSERVED" : "NOT OBSERVED") : "NO FRESH READING") +
      "\nEQUIPMENT: " + std::to_string(context.sensors_available) + " available, " +
          std::to_string(context.sensors_disconnected) + " disconnected, " +
          std::to_string(context.sensors_faulted) + " faulted" +
      "\nStale available sensor samples: " + std::to_string(context.sensors_with_stale_samples) +
      "\nSQUAD CONTEXT: LOCAL ONLY (no connection required)" +
      "\nContext uncertainty present: " + (context.uncertainty_present ? "YES" : "NO") +
      "\nNetwork required: NO";
  return to_java(env, text);
}


extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeEstimateTilt(JNIEnv* env, jclass,
                                                               jfloat ax, jfloat ay, jfloat az,
                                                               jlong event_timestamp_ns) {
  const auto estimate = g_orientation_estimator.update_accelerometer(ax, ay, az,
      static_cast<std::uint64_t>(event_timestamp_ns));
  char buffer[256]{};
  if (!estimate.has_estimate()) {
    std::snprintf(buffer, sizeof(buffer), "ORIENTATION INITIALIZING · collecting sensor reference");
  } else {
    const char* source = estimate.quality==boots::sensors::OrientationQuality::fused_estimate
        ? "ACCEL + GYRO FUSED"
        : (estimate.quality==boots::sensors::OrientationQuality::accelerometer_estimate
            ? "ACCELEROMETER ESTIMATE" : "ORIENTATION DEGRADED");
    if (estimate.platform_crosscheck_available) {
      std::snprintf(buffer, sizeof(buffer),
          "%s · pitch %.1f° · roll %.1f° · confidence %.2f · accel %.2f · gyro delta %.1f° · rotation delta %.1f°",
          source, estimate.pitch_degrees, estimate.roll_degrees, estimate.confidence,
          estimate.accelerometer_confidence, estimate.gyro_accel_disagreement_degrees,
          estimate.platform_disagreement_degrees);
    } else {
      std::snprintf(buffer, sizeof(buffer),
          "%s · pitch %.1f° · roll %.1f° · confidence %.2f · accel %.2f · gyro delta %.1f°",
          source, estimate.pitch_degrees, estimate.roll_degrees, estimate.confidence,
          estimate.accelerometer_confidence, estimate.gyro_accel_disagreement_degrees);
    }
  }
  return to_java(env, buffer);
}

extern "C" JNIEXPORT void JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeResetOrientation(JNIEnv*, jclass) {
  g_orientation_estimator.reset();
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeUpdateRotationVector(
    JNIEnv* env, jclass, jfloat heading, jfloat pitch, jfloat roll,
    jlong event_timestamp_ns, jboolean geomagnetic, jint accuracy) {
  const auto timestamp=static_cast<std::uint64_t>(event_timestamp_ns);
  g_orientation_estimator.update_rotation_vector(heading,pitch,roll,timestamp,
      geomagnetic==JNI_TRUE,static_cast<int>(accuracy));
  const auto estimate=g_orientation_estimator.snapshot(timestamp);
  const char* source=geomagnetic==JNI_TRUE ? "GEOMAGNETIC ROTATION VECTOR" : "ROTATION VECTOR";
  char buffer[256]{};
  if (estimate.platform_crosscheck_available) {
    std::snprintf(buffer,sizeof(buffer),
        "%s · heading %.1f° · pitch %.1f° · roll %.1f° · source confidence %.2f · tilt delta %.1f°",
        source,estimate.heading_degrees,pitch,roll,estimate.platform_confidence,
        estimate.platform_disagreement_degrees);
  } else {
    std::snprintf(buffer,sizeof(buffer),
        "%s · heading %.1f° · pitch %.1f° · roll %.1f° · source confidence %.2f · tilt cross-check pending",
        source,estimate.heading_degrees,pitch,roll,estimate.platform_confidence);
  }
  return to_java(env,buffer);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeUpdateGyroscope(JNIEnv* env, jclass,
                                                                  jfloat gx, jfloat gy, jfloat gz,
                                                                  jlong event_timestamp_ns) {
  g_orientation_estimator.update_gyroscope(gx, gy, gz,
      static_cast<std::uint64_t>(event_timestamp_ns));
  return to_java(env, "Gyroscope rotation sample incorporated into orientation estimate.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeSubmitMotion(JNIEnv* env, jclass, jfloat value, jlong supplied_now) {
  const auto now = static_cast<std::uint64_t>(supplied_now);
  boots::sensors::SensorObservation observation{};
  observation.sensor_id = 1;
  observation.sequence_number = ++g_motion_sequence;
  observation.monotonic_timestamp_ms = now;
  observation.kind = boots::sensors::ObservationKind::motion_intensity;
  observation.unit = boots::sensors::MeasurementUnit::normalized_ratio;
  observation.quality = boots::sensors::ObservationQuality::valid;
  observation.value = value;
  observation.confidence = 1.0f;
  const auto result = g_sensors.ingest(observation, now, 5000);
  return to_java(env, result == boots::sensors::IngestResult::accepted
      ? "Synthetic motion observation accepted."
      : "Observation rejected; inspect status and retry.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeRequestAssistance(JNIEnv* env, jclass, jlong supplied_now) {
  const auto now = static_cast<std::uint64_t>(supplied_now);
  boots::events::LocalEvent event{};
  event.event_id = ++g_event_sequence;
  event.kind = boots::events::EventKind::assistance_requested;
  event.severity = boots::events::EventSeverity::advisory;
  event.origin = boots::events::EventOrigin::wearer_action;
  event.created_at_ms = now;
  event.expires_at_ms = now + 60000;
  event.confidence = 1.0f;
  const auto result = g_events.publish(event, now);
  if (result == boots::events::PublishResult::accepted) {
    g_active_event_id = event.event_id;
    // Local field-test entry only; this is not a message from a remote guardian.
    boots::squad::AdvisoryEvent advisory{};
    advisory.pseudonymous_sender_id = kLocalGuardianId;
    advisory.sequence_number = ++g_timeline_sequence;
    advisory.created_at_ms = now;
    advisory.expires_at_ms = now + 60000;
    advisory.source_id = kLocalGuardianId;
    advisory.source_kind = boots::squad::EventSourceKind::wearer_input;
    advisory.kind = boots::squad::AdvisoryEventKind::assistance_request;
    advisory.severity = 1;
    advisory.confidence = 1.0f;
    advisory.reason_or_channel = static_cast<std::uint8_t>(
        boots::squad::AssistanceReason::assistance_requested);
    const auto timeline_result = g_squad_timeline.record_admitted(advisory, now);
    if (timeline_result == boots::squad::SquadEventTimeline::Result::stored) {
      const auto slot = static_cast<std::size_t>(
          advisory.sequence_number % g_timeline_links.size());
      g_timeline_links[slot] = {true, advisory.sequence_number, event.event_id};
      return to_java(env, "Local assistance request created and added to the local event timeline (simulation only).");
    }
    return to_java(env, "Local event created, but timeline entry was rejected.");
  }
  return to_java(env, "Could not create event; ledger may be full.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeAcknowledge(JNIEnv* env, jclass, jlong supplied_now) {
  const auto now = static_cast<std::uint64_t>(supplied_now);
  if (g_active_event_id == 0) return to_java(env, "There is no event to acknowledge.");
  const auto result = g_events.acknowledge(g_active_event_id, now);
  if (result == boots::events::AcknowledgeResult::acknowledged) {
    for (auto& link : g_timeline_links) {
      if (!link.occupied || link.local_event_id != g_active_event_id) continue;
      g_squad_timeline.acknowledge(kLocalGuardianId, link.sequence,
          kLocalGuardianId, now);
      break;
    }
    g_active_event_id = 0;
    return to_java(env, "Event acknowledged locally; matching timeline entry updated.");
  }
  return to_java(env, "Event could not be acknowledged (possibly expired).");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeSubmitPhysical(JNIEnv* env, jclass,
                                                                 jint sensor_kind, jfloat value,
                                                                 jlong event_timestamp_ms,
                                                                 jlong supplied_now_ms) {
  const auto now = static_cast<std::uint64_t>(supplied_now_ms);
  boots::sensors::SensorObservation observation{};
  observation.monotonic_timestamp_ms = static_cast<std::uint64_t>(event_timestamp_ms);
  observation.quality = boots::sensors::ObservationQuality::valid;
  observation.confidence = 1.0f;
  switch (sensor_kind) {
    case 1:
      observation.sensor_id=10; observation.sequence_number=++g_accelerometer_sequence;
      observation.kind=boots::sensors::ObservationKind::motion_intensity;
      observation.unit=boots::sensors::MeasurementUnit::normalized_ratio; break;
    case 2:
      observation.sensor_id=11; observation.sequence_number=++g_gyroscope_sequence;
      observation.kind=boots::sensors::ObservationKind::angular_velocity;
      observation.unit=boots::sensors::MeasurementUnit::radians_per_second; break;
    case 3:
      observation.sensor_id=12; observation.sequence_number=++g_other_sequences[0];
      observation.kind=boots::sensors::ObservationKind::magnetic_field;
      observation.unit=boots::sensors::MeasurementUnit::microtesla; break;
    case 4:
      observation.sensor_id=13; observation.sequence_number=++g_other_sequences[1];
      observation.kind=boots::sensors::ObservationKind::barometric_pressure;
      observation.unit=boots::sensors::MeasurementUnit::hectopascal; break;
    case 5:
      observation.sensor_id=14; observation.sequence_number=++g_other_sequences[2];
      observation.kind=boots::sensors::ObservationKind::ambient_illuminance;
      observation.unit=boots::sensors::MeasurementUnit::lux; break;
    case 6:
      observation.sensor_id=15; observation.sequence_number=++g_other_sequences[3];
      observation.kind=boots::sensors::ObservationKind::proximity;
      observation.unit=boots::sensors::MeasurementUnit::centimeters; break;
    case 7:
      observation.sensor_id=16; observation.sequence_number=++g_other_sequences[4];
      observation.kind=boots::sensors::ObservationKind::ambient_temperature;
      observation.unit=boots::sensors::MeasurementUnit::degrees_celsius; break;
    case 8:
      observation.sensor_id=17; observation.sequence_number=++g_other_sequences[5];
      observation.kind=boots::sensors::ObservationKind::ambient_humidity;
      observation.unit=boots::sensors::MeasurementUnit::percent; break;
    case 9:
      observation.sensor_id=18; observation.sequence_number=++g_other_sequences[6];
      observation.kind=boots::sensors::ObservationKind::linear_acceleration;
      observation.unit=boots::sensors::MeasurementUnit::meters_per_second_squared; break;
    case 10:
      observation.sensor_id=19; observation.sequence_number=++g_other_sequences[7];
      observation.kind=boots::sensors::ObservationKind::gravity_magnitude;
      observation.unit=boots::sensors::MeasurementUnit::meters_per_second_squared; break;
    case 11:
      observation.sensor_id=20; observation.sequence_number=++g_other_sequences[8];
      observation.kind=boots::sensors::ObservationKind::orientation_heading;
      observation.unit=boots::sensors::MeasurementUnit::degrees; break;
    default: return to_java(env, "Unsupported physical sensor kind.");
  }
  const auto result = g_sensors.ingest(observation, now, 120000);
  if (result == boots::sensors::IngestResult::accepted) {
    record_capability_for_sample(sensor_kind, static_cast<std::uint64_t>(event_timestamp_ms));
    if (sensor_kind == 1) {
      g_wearer_state.ingest_motion(value, observation.confidence,
          static_cast<std::uint64_t>(event_timestamp_ms));
    }
  }
  return to_java(env, result == boots::sensors::IngestResult::accepted
      ? "Physical sensor observation accepted."
      : "Physical sensor observation rejected.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeTimelineSnapshot(
    JNIEnv* env, jclass, jlong supplied_now) {
  const auto now = static_cast<std::uint64_t>(supplied_now);
  char buffer[8192]{};
  std::size_t used = 0;
  for (std::size_t i = 0; i < boots::squad::SquadEventTimeline::kCapacity; ++i) {
    boots::squad::SquadEventTimeline::Entry entry{};
    if (!g_squad_timeline.entry_at(i, now, entry)) continue;
    const char* state = "ACTIVE";
    switch (entry.state) {
      case boots::squad::SquadEventTimeline::State::active: state = "ACTIVE"; break;
      case boots::squad::SquadEventTimeline::State::acknowledged: state = "ACKNOWLEDGED"; break;
      case boots::squad::SquadEventTimeline::State::expired: state = "EXPIRED"; break;
      case boots::squad::SquadEventTimeline::State::resolved: state = "RESOLVED"; break;
      case boots::squad::SquadEventTimeline::State::cancelled: state = "CANCELLED"; break;
    }
    const int written = std::snprintf(buffer + used, sizeof(buffer) - used,
        "%llu|%s|%llu|%llu|%llu|%u|%s\n",
        static_cast<unsigned long long>(entry.event.sequence_number), state,
        static_cast<unsigned long long>(entry.acknowledged_at_ms),
        static_cast<unsigned long long>(entry.closed_at_ms),
        static_cast<unsigned long long>(entry.closing_guardian_id),
        entry.event.kind == boots::squad::AdvisoryEventKind::assistance_request ? 1U : 0U,
        boots::squad::SquadEventTimeline::summary(entry.event));
    if (written < 0 || static_cast<std::size_t>(written) >= sizeof(buffer) - used)
      break;
    used += static_cast<std::size_t>(written);
  }
  return to_java(env, buffer);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeAcknowledgeTimeline(
    JNIEnv* env, jclass, jlong sequence, jlong supplied_now) {
  const auto result = g_squad_timeline.acknowledge(
      kLocalGuardianId, static_cast<std::uint64_t>(sequence),
      kLocalGuardianId, static_cast<std::uint64_t>(supplied_now));
  using Result = boots::squad::SquadEventTimeline::Result;
  if (result == Result::stored) {
    for (auto& link : g_timeline_links) {
      if (!link.occupied || link.sequence != static_cast<std::uint64_t>(sequence))
        continue;
      const auto local_result = g_events.acknowledge(
          link.local_event_id, static_cast<std::uint64_t>(supplied_now));
      if (local_result == boots::events::AcknowledgeResult::acknowledged &&
          g_active_event_id == link.local_event_id) g_active_event_id = 0;
      break;
    }
    return to_java(env, "Timeline entry acknowledged locally. This does not resolve the request.");
  }
  if (result == Result::expired)
    return to_java(env, "This event has expired and can no longer be acknowledged.");
  if (result == Result::already_acknowledged)
    return to_java(env, "This event was already acknowledged locally.");
  return to_java(env, "Timeline acknowledgement was rejected.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeResolveTimeline(
    JNIEnv* env, jclass, jlong sequence, jlong supplied_now) {
  const auto result = g_squad_timeline.resolve_assistance(
      kLocalGuardianId, static_cast<std::uint64_t>(sequence),
      kLocalGuardianId, static_cast<std::uint64_t>(supplied_now));
  using Result = boots::squad::SquadEventTimeline::Result;
  if (result == Result::stored) {
    for (const auto& link : g_timeline_links) {
      if (!link.occupied || link.sequence != static_cast<std::uint64_t>(sequence)) continue;
      g_events.close(link.local_event_id, static_cast<std::uint64_t>(supplied_now), true);
      if (g_active_event_id == link.local_event_id) g_active_event_id = 0;
      break;
    }
    return to_java(env, "Assistance request marked RESOLVED locally. This records an explicit closure; it is not independently verified.");
  }
  if (result == Result::already_closed)
    return to_java(env, "This assistance request is already closed.");
  return to_java(env, "Assistance resolution was rejected.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeCancelTimeline(
    JNIEnv* env, jclass, jlong sequence, jlong supplied_now) {
  const auto result = g_squad_timeline.cancel_assistance(
      kLocalGuardianId, static_cast<std::uint64_t>(sequence),
      kLocalGuardianId, static_cast<std::uint64_t>(supplied_now));
  using Result = boots::squad::SquadEventTimeline::Result;
  if (result == Result::stored) {
    for (const auto& link : g_timeline_links) {
      if (!link.occupied || link.sequence != static_cast<std::uint64_t>(sequence)) continue;
      g_events.close(link.local_event_id, static_cast<std::uint64_t>(supplied_now), false);
      if (g_active_event_id == link.local_event_id) g_active_event_id = 0;
      break;
    }
    return to_java(env, "Assistance request CANCELLED locally.");
  }
  if (result == Result::already_closed)
    return to_java(env, "This assistance request is already closed.");
  return to_java(env, "Assistance cancellation was rejected.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeExportTimeline(
    JNIEnv* env, jclass, jlong supplied_now, jlong supplied_session_marker) {
  const auto now = static_cast<std::uint64_t>(supplied_now);
  const auto marker = static_cast<std::uint64_t>(supplied_session_marker);
  boots::squad::EventTimelineArchive archive{};
  if (!boots::squad::EventTimelineArchiveCodec::capture(
          g_squad_timeline, now, marker, archive))
    return to_java(env, "");
  std::ostringstream output;
  output << archive.version << ' ' << archive.clock_session_marker << ' '
         << archive.entry_count << ' ' << archive.dropped_oldest << '\n';
  output << std::setprecision(9);
  for (std::size_t i = 0; i < archive.entry_count; ++i) {
    const auto& entry = archive.entries[i];
    const auto& event = entry.event;
    output << 1 << ' ' << event.schema_version << ' '
           << event.pseudonymous_sender_id << ' ' << event.sequence_number << ' '
           << event.created_at_ms << ' ' << event.expires_at_ms << ' '
           << event.source_id << ' ' << static_cast<unsigned>(event.source_kind) << ' '
           << static_cast<unsigned>(event.kind) << ' '
           << static_cast<unsigned>(event.severity) << ' ' << event.confidence << ' '
           << static_cast<unsigned>(event.reason_or_channel) << ' '
           << static_cast<unsigned>(event.condition) << ' '
           << static_cast<unsigned>(event.value_unit) << ' ' << event.value << ' '
           << static_cast<unsigned>(entry.state) << ' '
           << entry.acknowledged_at_ms << ' '
           << entry.acknowledging_guardian_id << ' '
           << entry.closed_at_ms << ' '
           << entry.closing_guardian_id << '\n';
  }
  return to_java(env, output.str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeRestoreTimeline(
    JNIEnv* env, jclass, jstring serialized, jlong supplied_now,
    jlong supplied_session_marker) {
  if (serialized == nullptr) return to_java(env, "Timeline archive is empty.");
  const char* raw = env->GetStringUTFChars(serialized, nullptr);
  if (raw == nullptr) return to_java(env, "Timeline archive could not be read.");
  std::istringstream input(raw);
  env->ReleaseStringUTFChars(serialized, raw);

  boots::squad::EventTimelineArchive archive{};
  if (!(input >> archive.version >> archive.clock_session_marker >>
        archive.entry_count >> archive.dropped_oldest) ||
      archive.entry_count > boots::squad::SquadEventTimeline::kCapacity)
    return to_java(env, "Timeline archive header is invalid.");
  for (std::size_t i = 0; i < archive.entry_count; ++i) {
    unsigned occupied = 0, source = 0, kind = 0, severity = 0;
    unsigned reason = 0, condition = 0, unit = 0, state = 0;
    auto& entry = archive.entries[i];
    auto& event = entry.event;
    if (!(input >> occupied >> event.schema_version >>
          event.pseudonymous_sender_id >> event.sequence_number >>
          event.created_at_ms >> event.expires_at_ms >> event.source_id >>
          source >> kind >> severity >> event.confidence >> reason >>
          condition >> unit >> event.value >> state >>
          entry.acknowledged_at_ms >> entry.acknowledging_guardian_id))
      return to_java(env, "Timeline archive record is malformed.");
    if (archive.version >= 2 &&
        !(input >> entry.closed_at_ms >> entry.closing_guardian_id))
      return to_java(env, "Timeline archive closure metadata is malformed.");
    if (occupied != 1 || source > 255 || kind > 255 || severity > 255 ||
        reason > 255 || condition > 255 || unit > 255 || state > 255)
      return to_java(env, "Timeline archive record contains invalid enum values.");
    entry.occupied = true;
    event.source_kind = static_cast<boots::squad::EventSourceKind>(source);
    event.kind = static_cast<boots::squad::AdvisoryEventKind>(kind);
    event.severity = static_cast<std::uint8_t>(severity);
    event.reason_or_channel = static_cast<std::uint8_t>(reason);
    event.condition = static_cast<std::uint8_t>(condition);
    event.value_unit = static_cast<boots::squad::EventValueUnit>(unit);
    entry.state = static_cast<boots::squad::SquadEventTimeline::State>(state);
  }
  std::string trailing;
  if (input >> trailing)
    return to_java(env, "Timeline archive contains unexpected trailing data.");
  boots::squad::SquadEventTimeline restored;
  if (!boots::squad::EventTimelineArchiveCodec::restore(
          archive, static_cast<std::uint64_t>(supplied_now),
          static_cast<std::uint64_t>(supplied_session_marker), restored))
    return to_java(env, "Timeline archive failed validation; it was not restored.");
  g_squad_timeline = restored;
  g_timeline_sequence = 0;
  for (std::size_t i = 0; i < boots::squad::SquadEventTimeline::kCapacity; ++i) {
    boots::squad::SquadEventTimeline::Entry entry{};
    if (g_squad_timeline.entry_at(i, static_cast<std::uint64_t>(supplied_now), entry) &&
        entry.event.pseudonymous_sender_id == kLocalGuardianId &&
        entry.event.sequence_number > g_timeline_sequence)
      g_timeline_sequence = entry.event.sequence_number;
  }
  return to_java(env, "Timeline archive restored from private local storage.");
}


extern "C" JNIEXPORT jboolean JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeInitializePeerState(JNIEnv*, jclass) {
  g_peer_sessions = boots::squad::PeerSessionRegistry{};
  g_peer_state_initialized = true;
  return JNI_TRUE;
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeRestorePeerState(
    JNIEnv* env, jclass, jbyteArray serialized) {
  if (serialized == nullptr) return JNI_FALSE;
  const jsize length = env->GetArrayLength(serialized);
  if (length < 12 || length > static_cast<jsize>(
          boots::squad::PeerStateArchive::kMaximumBytes))
    return JNI_FALSE;
  boots::squad::PeerStateArchive archive{};
  archive.size = static_cast<std::size_t>(length);
  env->GetByteArrayRegion(serialized, 0, length,
      reinterpret_cast<jbyte*>(archive.bytes.data()));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return JNI_FALSE;
  }
  boots::squad::PeerSessionRegistry candidate;
  if (!boots::squad::PeerStateArchiveCodec::decode(archive, candidate))
    return JNI_FALSE;
  g_peer_sessions = candidate;
  g_peer_state_initialized = true;
  return JNI_TRUE;
}

extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeExportPeerState(
    JNIEnv* env, jclass) {
  if (!g_peer_state_initialized) return nullptr;
  boots::squad::PeerStateArchive archive{};
  if (!boots::squad::PeerStateArchiveCodec::encode(g_peer_sessions, archive))
    return nullptr;
  jbyteArray output = env->NewByteArray(static_cast<jsize>(archive.size));
  if (output == nullptr) return nullptr;
  env->SetByteArrayRegion(output, 0, static_cast<jsize>(archive.size),
      reinterpret_cast<const jbyte*>(archive.bytes.data()));
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    return nullptr;
  }
  return output;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeProvisionLocalTestPeer(
    JNIEnv* env, jclass, jlong supplied_peer_id) {
  if (!g_peer_state_initialized)
    return to_java(env, "Squad peer storage is unavailable; local guardian remains active.");
  if (supplied_peer_id <= 0)
    return to_java(env, "Peer identifier must be a positive nonzero value.");
  const auto result = g_peer_sessions.provision_peer(
      static_cast<std::uint64_t>(supplied_peer_id));
  using Result = boots::squad::PeerSessionResult;
  if (result == Result::accepted)
    return to_java(env, "LOCAL TEST PEER provisioned. No authentication or connection was created.");
  if (result == Result::already_provisioned)
    return to_java(env, "LOCAL TEST PEER is already provisioned.");
  if (result == Result::capacity)
    return to_java(env, "Peer registry is full.");
  return to_java(env, "Peer identifier was rejected.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativeRevokeLocalTestPeer(
    JNIEnv* env, jclass, jlong supplied_peer_id, jlong supplied_now) {
  if (!g_peer_state_initialized)
    return to_java(env, "Squad peer storage is unavailable; local guardian remains active.");
  if (supplied_peer_id <= 0 || supplied_now <= 0)
    return to_java(env, "Peer identifier and monotonic timestamp must be positive.");
  const auto result = g_peer_sessions.revoke(
      static_cast<std::uint64_t>(supplied_peer_id),
      static_cast<std::uint64_t>(supplied_now));
  if (result == boots::squad::PeerSessionResult::accepted)
    return to_java(env, "LOCAL TEST PEER revoked in the local registry.");
  if (result == boots::squad::PeerSessionResult::unknown_peer)
    return to_java(env, "Peer is not present in the local registry.");
  return to_java(env, "Peer revocation was rejected.");
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_crypticsystems_boots_MainActivity_nativePeerStateSnapshot(
    JNIEnv* env, jclass) {
  if (!g_peer_state_initialized)
    return to_java(env, "SQUAD PEER STORAGE: UNAVAILABLE · squad admission disabled");
  std::string output = "SQUAD PEER STORAGE: READY · local records only";
  for (std::size_t i = 0; i < boots::squad::PeerSessionRegistry::kPeerCapacity; ++i) {
    boots::squad::PersistentPeerRecord record{};
    if (!g_peer_sessions.persistent_record_at(i, record)) continue;
    output.push_back(static_cast<char>(10));
    output += "LOCAL TEST PEER " + std::to_string(record.peer_id) +
        " · " + (record.revoked ? "REVOKED" : "PROVISIONED") +
        " · last epoch " + std::to_string(record.last_epoch);
  }
  if (g_peer_sessions.stored_peer_count() == 0) {
    output.push_back(static_cast<char>(10));
    output += "No local peer records.";
  }
  return to_java(env, output);
}
