#include "squad/message_types.h"

#include <cassert>
#include <limits>

int main() {
  using namespace boots::squad;

  WearerStatusMessage message{};
  message.pseudonymous_sender_id = 42;
  message.observation.sequence_number = 1;
  message.observation.created_at_ms = 1000;
  message.observation.expires_at_ms = 2000;
  message.observation.confidence = 0.9f;
  message.status = WearerStatus::okay;

  assert(has_valid_structure(message));

  auto invalid = message;
  invalid.schema_version = 2;
  assert(!has_valid_structure(invalid));

  invalid = message;
  invalid.observation.expires_at_ms = 1000;
  assert(!has_valid_structure(invalid));

  invalid = message;
  invalid.observation.confidence =
      std::numeric_limits<float>::quiet_NaN();
  assert(!has_valid_structure(invalid));

  invalid = message;
  invalid.pseudonymous_sender_id = 0;
  assert(!has_valid_structure(invalid));

  return 0;
}
