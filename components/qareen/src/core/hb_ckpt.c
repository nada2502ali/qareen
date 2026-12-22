/* The checkpoint format's parser, in a file with no device dependency so a host suite can drive every branch.
 * The layout and the reasoning for every width are in hb_ckpt.h; the study behind them was written outside this
 * repository and is not kept here. */
#include "hb_ckpt.h"
#include <stdio.h>
#include <string.h>

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

const char *hb_ckpt_verdict_name(hb_ckpt_verdict_t v)
{
    switch (v) {
    case HB_CKPT_OK:            return "version_1";
    case HB_CKPT_OLD_SHAPE:     return "old_shape";
    case HB_CKPT_ABSENT:        return "absent";
    case HB_CKPT_TRUNCATED:     return "truncated";
    case HB_CKPT_TOO_LONG:      return "too_long";
    case HB_CKPT_BAD_VERSION:   return "bad_version";
    case HB_CKPT_BAD_ALGORITHM: return "bad_algorithm";
    case HB_CKPT_BAD_LENGTH:    return "bad_length";
    default:                    return "unknown";
    }
}

hb_ckpt_verdict_t hb_ckpt_parse(const uint8_t *blob, size_t len, hb_ckpt_t *out, char *why, size_t wn)
{
    if (why && wn) why[0] = '\0';

    /* Absence is the caller's to prove, and it proves it by the path. A NULL blob is the caller saying it has
     * nothing, which is not the same sentence as a file it opened and could not use. */
    if (!blob) {
        if (why) snprintf(why, wn, "no checkpoint was handed over to read");
        return HB_CKPT_ABSENT;
    }
    if (len < HB_CKPT_MAGIC_LEN) {
        if (why) snprintf(why, wn, "the checkpoint carries %u byte(s), too few to hold a magic",
                          (unsigned)len);
        return HB_CKPT_TRUNCATED;
    }
    if (memcmp(blob + HB_CKPT_OFF_MAGIC, "QRCK", HB_CKPT_MAGIC_LEN) != 0) {
        /* The shape written before this format: four bytes of key id then the signature. Named, not assumed,
         * because the station refuses it by name and the operator is the one who has to know which they hold. */
        if (len <= HB_CKPT_KEY_ID_LEN) {
            if (why) snprintf(why, wn, "the checkpoint carries %u byte(s) and is neither shape: too short for a "
                              "key id and a signature", (unsigned)len);
            return HB_CKPT_TRUNCATED;
        }
        if (why) snprintf(why, wn, "the checkpoint is the older shape: %u byte(s) of key id followed by a "
                          "signature, with no magic and no head", (unsigned)HB_CKPT_KEY_ID_LEN);
        return HB_CKPT_OLD_SHAPE;
    }

    if (len < HB_CKPT_OFF_KEY_ID) {
        if (why) snprintf(why, wn, "the checkpoint says QRCK and carries %u byte(s), too few to hold a version",
                          (unsigned)len);
        return HB_CKPT_TRUNCATED;
    }
    const uint8_t version = blob[HB_CKPT_OFF_VERSION];
    if (version != HB_CKPT_VERSION) {
        if (why) snprintf(why, wn, "the checkpoint is version %u and this build reads version %u",
                          (unsigned)version, (unsigned)HB_CKPT_VERSION);
        return HB_CKPT_BAD_VERSION;
    }

    if (len < HB_CKPT_OFF_HEAD) {
        if (why) snprintf(why, wn, "the checkpoint is version 1 and carries %u byte(s), too few to hold its "
                          "key id, algorithm, signature length and head", (unsigned)len);
        return HB_CKPT_TRUNCATED;
    }

    const uint32_t key_id = le32(blob + HB_CKPT_OFF_KEY_ID);
    const uint8_t alg = blob[HB_CKPT_OFF_ALG];
    const uint16_t sig_len = le16(blob + HB_CKPT_OFF_SIGLEN);

    if (alg != HB_CKPT_ALG_RSA3072_SHA256) {
        if (why) snprintf(why, wn, "the checkpoint names algorithm %u and this build has only %u (RSA-3072 with "
                          "SHA-256)", (unsigned)alg, (unsigned)HB_CKPT_ALG_RSA3072_SHA256);
        return HB_CKPT_BAD_ALGORITHM;
    }
    if (sig_len != HB_CKPT_ALG1_SIG_LEN) {
        if (why) snprintf(why, wn, "the checkpoint declares a %u-byte signature and algorithm %u implies %u",
                          (unsigned)sig_len, (unsigned)alg, (unsigned)HB_CKPT_ALG1_SIG_LEN);
        return HB_CKPT_BAD_LENGTH;
    }

    const size_t total = HB_CKPT_OFF_SIG + (size_t)sig_len;
    if (len < total) {
        if (why) snprintf(why, wn, "the checkpoint declares %u bytes and carries %u, so it is cut short",
                          (unsigned)total, (unsigned)len);
        return HB_CKPT_TRUNCATED;
    }
    if (len > total) {
        if (why) snprintf(why, wn, "the checkpoint declares %u bytes and carries %u, so there is more after it "
                          "than the format allows", (unsigned)total, (unsigned)len);
        return HB_CKPT_TOO_LONG;
    }

    if (out) {
        out->key_id = key_id;
        out->algorithm = alg;
        out->sig_len = sig_len;
        out->head = blob + HB_CKPT_OFF_HEAD;
        out->sig = blob + HB_CKPT_OFF_SIG;
        out->total = total;
    }
    if (why) snprintf(why, wn, "the checkpoint is version 1: key %u, algorithm %u, %u bytes",
                      (unsigned)key_id, (unsigned)alg, (unsigned)total);
    return HB_CKPT_OK;
}
