#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The running image's own digest, so the boot check can compare it with the manifest's.
 *
 * Q553: nothing on the board measured the image it booted, so hb_boot_trust_eval was always called with a NULL digest
 * and the honest verdict on every device was UNVERIFIABLE. That is a state, not a check, and Q732 made it decisive: a
 * board that cannot prove what it runs refuses gated effects. This is the producer.
 *
 * It answers false when it cannot read the image, and false is never a pass: a caller that gets false passes NULL to
 * the eval and the eval answers UNVERIFIABLE with the reason. The two must not be confused - "I could not read it" and
 * "it matches" are different sentences and the whole boot state depends on keeping them apart. */
bool hb_hal_image_digest(uint8_t out[32]);
