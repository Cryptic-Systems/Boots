#pragma once

#include "squad/peer_session.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace boots::squad {

// Bounded binary snapshot for app-private atomic storage. It contains only
// pseudonymous peer IDs, revocation flags and epoch high-water marks.
struct PeerStateArchive {
  static constexpr std::uint16_t kVersion = 1;
  static constexpr std::size_t kHeaderBytes = 8;
  static constexpr std::size_t kRecordBytes = 17;
  static constexpr std::size_t kChecksumBytes = 4;
  static constexpr std::size_t kMaximumBytes =
      kHeaderBytes + PeerSessionRegistry::kPeerCapacity * kRecordBytes +
      kChecksumBytes;

  std::array<std::uint8_t, kMaximumBytes> bytes{};
  std::size_t size{0};
};

class PeerStateArchiveCodec {
 public:
  static bool encode(const PeerSessionRegistry& registry,
                     PeerStateArchive& out) noexcept {
    PeerStateArchive candidate{};
    candidate.bytes[0] = 'B'; candidate.bytes[1] = 'P';
    candidate.bytes[2] = 'S'; candidate.bytes[3] = 'Q';
    put_u16(candidate.bytes, 4, PeerStateArchive::kVersion);

    std::uint16_t count = 0;
    for (std::size_t i = 0; i < PeerSessionRegistry::kPeerCapacity; ++i) {
      PersistentPeerRecord record{};
      if (!registry.persistent_record_at(i, record)) continue;
      const std::size_t offset = PeerStateArchive::kHeaderBytes +
          static_cast<std::size_t>(count) * PeerStateArchive::kRecordBytes;
      put_u64(candidate.bytes, offset, record.peer_id);
      put_u64(candidate.bytes, offset + 8, record.last_epoch);
      candidate.bytes[offset + 16] = record.revoked ? 1U : 0U;
      ++count;
    }
    put_u16(candidate.bytes, 6, count);
    const std::size_t payload_size = PeerStateArchive::kHeaderBytes +
        static_cast<std::size_t>(count) * PeerStateArchive::kRecordBytes;
    put_u32(candidate.bytes, payload_size, checksum(candidate.bytes, payload_size));
    candidate.size = payload_size + PeerStateArchive::kChecksumBytes;
    out = candidate;
    return true;
  }

  // Decode into a temporary registry and replace destination only after the
  // entire archive, checksum, schema and every record have been validated.
  static bool decode(const PeerStateArchive& archive,
                    PeerSessionRegistry& destination) noexcept {
    if (archive.size < PeerStateArchive::kHeaderBytes +
                           PeerStateArchive::kChecksumBytes ||
        archive.size > PeerStateArchive::kMaximumBytes)
      return false;
    const auto& b = archive.bytes;
    if (b[0] != 'B' || b[1] != 'P' || b[2] != 'S' || b[3] != 'Q' ||
        get_u16(b, 4) != PeerStateArchive::kVersion)
      return false;
    const std::uint16_t count = get_u16(b, 6);
    if (count > PeerSessionRegistry::kPeerCapacity) return false;
    const std::size_t payload_size = PeerStateArchive::kHeaderBytes +
        static_cast<std::size_t>(count) * PeerStateArchive::kRecordBytes;
    if (archive.size != payload_size + PeerStateArchive::kChecksumBytes ||
        get_u32(b, payload_size) != checksum(b, payload_size))
      return false;

    PeerSessionRegistry candidate;
    for (std::size_t i = 0; i < count; ++i) {
      const std::size_t offset = PeerStateArchive::kHeaderBytes +
          i * PeerStateArchive::kRecordBytes;
      PersistentPeerRecord record{};
      record.peer_id = get_u64(b, offset);
      record.last_epoch = get_u64(b, offset + 8);
      const auto flags = b[offset + 16];
      if (flags > 1U) return false;
      record.revoked = flags == 1U;
      if (!candidate.restore_persistent_record(record)) return false;
    }
    destination = candidate;
    return true;
  }

 private:
  static void put_u16(std::array<std::uint8_t, PeerStateArchive::kMaximumBytes>& b,
                      std::size_t at, std::uint16_t value) noexcept {
    b[at] = static_cast<std::uint8_t>(value);
    b[at + 1] = static_cast<std::uint8_t>(value >> 8);
  }
  static void put_u32(std::array<std::uint8_t, PeerStateArchive::kMaximumBytes>& b,
                      std::size_t at, std::uint32_t value) noexcept {
    for (unsigned i = 0; i < 4; ++i)
      b[at + i] = static_cast<std::uint8_t>(value >> (i * 8));
  }
  static void put_u64(std::array<std::uint8_t, PeerStateArchive::kMaximumBytes>& b,
                      std::size_t at, std::uint64_t value) noexcept {
    for (unsigned i = 0; i < 8; ++i)
      b[at + i] = static_cast<std::uint8_t>(value >> (i * 8));
  }
  static std::uint16_t get_u16(
      const std::array<std::uint8_t, PeerStateArchive::kMaximumBytes>& b,
      std::size_t at) noexcept {
    return static_cast<std::uint16_t>(b[at]) |
           static_cast<std::uint16_t>(static_cast<std::uint16_t>(b[at + 1]) << 8);
  }
  static std::uint32_t get_u32(
      const std::array<std::uint8_t, PeerStateArchive::kMaximumBytes>& b,
      std::size_t at) noexcept {
    std::uint32_t value = 0;
    for (unsigned i = 0; i < 4; ++i)
      value |= static_cast<std::uint32_t>(b[at + i]) << (i * 8);
    return value;
  }
  static std::uint64_t get_u64(
      const std::array<std::uint8_t, PeerStateArchive::kMaximumBytes>& b,
      std::size_t at) noexcept {
    std::uint64_t value = 0;
    for (unsigned i = 0; i < 8; ++i)
      value |= static_cast<std::uint64_t>(b[at + i]) << (i * 8);
    return value;
  }
  static std::uint32_t checksum(
      const std::array<std::uint8_t, PeerStateArchive::kMaximumBytes>& b,
      std::size_t size) noexcept {
    std::uint32_t value = 2166136261U;
    for (std::size_t i = 0; i < size; ++i) {
      value ^= b[i];
      value *= 16777619U;
    }
    return value;
  }
};

}  // namespace boots::squad
