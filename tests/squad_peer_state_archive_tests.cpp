#include "squad/peer_state_archive.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

using namespace boots::squad;

int main() {
  PeerSessionRegistry source;
  CHECK(source.provision_peer(41) == PeerSessionResult::accepted);
  CHECK(source.provision_peer(42) == PeerSessionResult::accepted);
  SessionVerification first{true, true, 41, 7, 5000};
  SessionVerification second{true, true, 42, 3, 5000};
  CHECK(source.establish(41, first, 1000) == PeerSessionResult::accepted);
  CHECK(source.establish(42, second, 1000) == PeerSessionResult::accepted);
  CHECK(source.revoke(42, 1100) == PeerSessionResult::accepted);

  PeerStateArchive archive{};
  CHECK(PeerStateArchiveCodec::encode(source, archive));
  CHECK(archive.size == PeerStateArchive::kHeaderBytes +
      2 * PeerStateArchive::kRecordBytes + PeerStateArchive::kChecksumBytes);

  // A process restart restores identity, revocation and epoch high-water marks,
  // but deliberately restores no authenticated/live session.
  PeerSessionRegistry restored;
  CHECK(PeerStateArchiveCodec::decode(archive, restored));
  CHECK(restored.stored_peer_count() == 2);
  CHECK(restored.state(41, 2000) == PeerSessionState::provisioned);
  CHECK(restored.state(42, 2000) == PeerSessionState::revoked);
  auto replay = first;
  replay.expires_at_ms = 6000;
  CHECK(restored.establish(41, replay, 2100) == PeerSessionResult::stale_epoch);
  CHECK(restored.establish(42, second, 2100) == PeerSessionResult::unknown_peer);

  // A fresh authenticated epoch is accepted; the old epoch is not.
  first.session_epoch = 8;
  first.expires_at_ms = 6000;
  CHECK(restored.establish(41, first, 2200) == PeerSessionResult::accepted);

  // Re-provisioning a revoked identity does not erase its epoch high-water mark.
  CHECK(restored.provision_peer(42) == PeerSessionResult::accepted);
  CHECK(restored.establish(42, second, 2300) == PeerSessionResult::stale_epoch);
  second.session_epoch = 4;
  second.expires_at_ms = 6000;
  CHECK(restored.establish(42, second, 2300) == PeerSessionResult::accepted);

  // Corruption, truncation, unsupported schema, invalid flags and duplicate
  // identities fail transactionally without changing the destination.
  PeerSessionRegistry untouched;
  CHECK(untouched.provision_peer(99) == PeerSessionResult::accepted);
  auto corrupt = archive;
  corrupt.bytes[10] ^= 0x40U;
  CHECK(!PeerStateArchiveCodec::decode(corrupt, untouched));
  CHECK(untouched.stored_peer_count() == 1);
  corrupt = archive;
  --corrupt.size;
  CHECK(!PeerStateArchiveCodec::decode(corrupt, untouched));
  corrupt = archive;
  corrupt.bytes[4] = 99;
  CHECK(!PeerStateArchiveCodec::decode(corrupt, untouched));
  corrupt = archive;
  corrupt.bytes[PeerStateArchive::kHeaderBytes + 16] = 2;
  // Recompute checksum to prove semantic validation is independent of checksum.
  const std::size_t payload = PeerStateArchive::kHeaderBytes +
      2 * PeerStateArchive::kRecordBytes;
  std::uint32_t hash = 2166136261U;
  for (std::size_t i = 0; i < payload; ++i) {
    hash ^= corrupt.bytes[i];
    hash *= 16777619U;
  }
  for (unsigned i = 0; i < 4; ++i)
    corrupt.bytes[payload + i] = static_cast<std::uint8_t>(hash >> (i * 8));
  CHECK(!PeerStateArchiveCodec::decode(corrupt, untouched));
  corrupt = archive;
  for (unsigned i = 0; i < 8; ++i)
    corrupt.bytes[PeerStateArchive::kHeaderBytes + PeerStateArchive::kRecordBytes + i] =
        corrupt.bytes[PeerStateArchive::kHeaderBytes + i];
  hash = 2166136261U;
  for (std::size_t i = 0; i < payload; ++i) {
    hash ^= corrupt.bytes[i];
    hash *= 16777619U;
  }
  for (unsigned i = 0; i < 4; ++i)
    corrupt.bytes[payload + i] = static_cast<std::uint8_t>(hash >> (i * 8));
  CHECK(!PeerStateArchiveCodec::decode(corrupt, untouched));
  CHECK(untouched.stored_peer_count() == 1);
  CHECK(untouched.state(99, 1000) == PeerSessionState::provisioned);

  // Fixed capacity is exactly the peer registry capacity.
  PeerSessionRegistry full;
  for (std::uint64_t id = 1; id <= PeerSessionRegistry::kPeerCapacity; ++id)
    CHECK(full.provision_peer(id) == PeerSessionResult::accepted);
  PeerStateArchive full_archive{};
  CHECK(PeerStateArchiveCodec::encode(full, full_archive));
  PeerSessionRegistry full_restored;
  CHECK(PeerStateArchiveCodec::decode(full_archive, full_restored));
  CHECK(full_restored.stored_peer_count() == PeerSessionRegistry::kPeerCapacity);
  return 0;
}
