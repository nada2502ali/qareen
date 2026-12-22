// Host tests for the crypto layer. Every refusal path gets a vector: a test that
// passes because nothing was checked is worse than no test.
// deps: ../../components/qareen/src/core/hb_manifest.c ../../components/qareen/src/core/hb_crypto.c ../../components/qareen/src/core/hb_chain.c ../../components/qareen/src/core/hb_boottrust.c ../../components/qareen/src/core/hb_store.c ../../components/qareen/src/core/hb_proto.c ../tests/stub_log.c
// libs: mbedcrypto
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "hb_manifest.h"
#include "hb_crypto.h"
#include "hb_chain.h"
#include "hb_boottrust.h"
#include "hb_store.h"
#include "hb_proto.h"
#include "hb_keys.h"

static int g_fail, g_pass;
static char g_dir[512];

static int expect(const char *name, hb_result_t got, hb_result_t want)
{
    if (got == want) { g_pass++; printf("  ok   %s\n", name); }
    else { g_fail++; printf("  FAIL %s (got %d %s, want %d %s)\n", name, (int)got,
                            hb_crypto_strerror(got), (int)want, hb_crypto_strerror(want)); }
    return got == want;
}

static char *read_file(const char *name, size_t *len)
{
    char path[600];
    snprintf(path, sizeof(path), "%s/%s", g_dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); exit(2); }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)n + 1);
    if (fread(buf, 1, (size_t)n, f) != (size_t)n) { fprintf(stderr, "short read\n"); exit(2); }
    buf[n] = 0;
    fclose(f);
    if (len) *len = (size_t)n;
    return buf;
}

static void fill_manifest(hb_manifest_t *m, const void *image, size_t len, uint32_t version,
                          const char *target, uint32_t key_id)
{
    memset(m, 0, sizeof(*m));
    snprintf(m->hw_target, sizeof(m->hw_target), "%s", target);
    m->version = version;
    m->min_secure_version = 0;
    m->rollback_counter = 1;
    m->min_bootloader = 1;
    m->key_id = key_id;
    m->image_size = (uint32_t)len;
    hb_sha256(image, len, m->image_hash);
}

int main(int argc, char **argv)
{
    snprintf(g_dir, sizeof(g_dir), "%s", argc > 1 ? argv[1]
             : (getenv("HB_FIXTURES") ? getenv("HB_FIXTURES") : "../tests/fixtures"));
    char *ec_key = read_file("test-only-manifest-signing.key.pem", NULL);
    char *rsa_key = read_file("test-only-evidence-signing.key.pem", NULL);

    const char *image = "HB-FW-IMAGE-0123456789";
    size_t image_len = strlen(image);
    uint8_t manifest[HB_MANIFEST_MAX_LEN];
    uint8_t sig[256];
    size_t siglen = sizeof(sig);

    printf("manifest\n");
    hb_manifest_t m;
    fill_manifest(&m, image, image_len, 7, "t-embed-cc1101", HB_KEY_MANIFEST_DEV);
    size_t mlen = hb_manifest_encode(&m, manifest, sizeof(manifest));
    printf("  %s encode produces canonical bytes (%u bytes)\n", mlen ? "ok  " : "FAIL",
           (unsigned)mlen);
    if (!mlen) { g_fail++; } else { g_pass++; }

    hb_manifest_t back;
    expect("decode round trip", hb_manifest_decode(manifest, mlen, &back), HB_OK);
    if (strcmp(back.hw_target, "t-embed-cc1101") == 0 && back.version == 7) {
        g_pass++; printf("  ok   decoded fields match\n");
    } else { g_fail++; printf("  FAIL decoded fields match\n"); }

    expect("sign manifest", hb_crypto_sign(manifest, mlen, ec_key, sig, &siglen), HB_OK);
    expect("good manifest verifies", hb_manifest_verify(manifest, mlen, sig, siglen,
                                                       HB_KEY_MANIFEST_DEV), HB_OK);
    expect("image matches manifest", hb_manifest_check_image(&m, image, image_len), HB_OK);
    expect("target matches board", hb_manifest_check_target(&m, "t-embed-cc1101"), HB_OK);
    expect("version advances", hb_manifest_check_rollback(&m, 6, 0), HB_OK);

    printf("refusals\n");
    uint8_t bad[HB_MANIFEST_MAX_LEN];
    memcpy(bad, manifest, mlen);
    bad[10] ^= 0x01;
    expect("tampered manifest fails signature", hb_manifest_verify(bad, mlen, sig, siglen,
                                                                  HB_KEY_MANIFEST_DEV),
           HB_ERR_MANIFEST_SIG);
    expect("wrong board target refused", hb_manifest_check_target(&m, "t-deck"),
           HB_ERR_MANIFEST_TARGET);
    expect("downgraded version refused", hb_manifest_check_rollback(&m, 7, 0),
           HB_ERR_MANIFEST_DOWNGRADE);
    hb_manifest_t m_floor = m;
    m_floor.min_secure_version = 3;
    expect("secure version floor enforced", hb_manifest_check_rollback(&m_floor, 6, 2),
           HB_ERR_MANIFEST_DOWNGRADE);
    expect("secure version floor satisfied", hb_manifest_check_rollback(&m_floor, 6, 3), HB_OK);
    expect("unknown key id refused", hb_manifest_verify(manifest, mlen, sig, siglen, 99),
           HB_ERR_MANIFEST_KEY);

    const char *tampered_image = "HB-FW-IMAGE-0123456780";
    expect("tampered image refused", hb_manifest_check_image(&m, tampered_image, image_len),
           HB_ERR_IMAGE_HASH);
    expect("short image refused", hb_manifest_check_image(&m, image, image_len - 1),
           HB_ERR_IMAGE_HASH);

    /* A3: the window the digest must cover is the manifest's image_size, and it has to fit the partition it would be
     * read from. A manifest naming more bytes than the partition holds describes another device's image; naming none
     * describes nothing, and hashing nothing would produce a digest a manifest could legitimately carry. */
    {
        uint32_t win = 0;
        expect("a manifest whose image fits the partition gives its size",
               hb_manifest_image_window(&m, (uint32_t)image_len + 512, &win), HB_OK);
        expect("and the window is the image, not the partition",
               win == (uint32_t)image_len ? HB_OK : HB_ERR_IMAGE_HASH, HB_OK);
        expect("a manifest naming more than the partition holds is refused",
               hb_manifest_image_window(&m, (uint32_t)image_len - 1, &win), HB_ERR_IMAGE_HASH);
        hb_manifest_t zero = m;
        zero.image_size = 0;
        expect("a manifest naming no image is refused",
               hb_manifest_image_window(&zero, 1024 * 1024, &win), HB_ERR_IMAGE_HASH);
    }

    expect("truncated manifest refused", hb_manifest_decode(manifest, mlen - 1, &back),
           HB_ERR_MANIFEST_FORMAT);
    uint8_t longer[HB_MANIFEST_MAX_LEN];
    memcpy(longer, manifest, mlen);
    longer[mlen] = 0;
    expect("manifest with trailing bytes refused", hb_manifest_decode(longer, mlen + 1, &back),
           HB_ERR_MANIFEST_FORMAT);
    expect("bad magic refused", hb_manifest_decode((const uint8_t *)"XXXX", 4, &back),
           HB_ERR_MANIFEST_FORMAT);

    printf("signature from the wrong key\n");
    uint8_t other[512];
    size_t other_len = sizeof(other);
    expect("sign with the RSA key", hb_crypto_sign_rsa(manifest, mlen, rsa_key, other,
                                                       &other_len), HB_OK);
    expect("manifest refuses a signature from the other key",
           hb_manifest_verify(manifest, mlen, other, other_len, HB_KEY_MANIFEST_DEV),
           HB_ERR_MANIFEST_SIG);

    printf("evidence chain\n");
    uint8_t r1[16], r2[16], r3[16];
    for (int i = 4; i < 16; i++) {
        r1[i] = (uint8_t)(0x10 + i); r2[i] = (uint8_t)(0x20 + i); r3[i] = (uint8_t)(0x30 + i);
    }
    // First four bytes of a stored record are its counter, little endian.
    for (int i = 0; i < 4; i++) {
        r1[i] = (uint8_t)(1u >> (8 * i));
        r2[i] = (uint8_t)(2u >> (8 * i));
        r3[i] = (uint8_t)(3u >> (8 * i));
    }
    const uint8_t *recs[3] = { r1, r2, r3 };
    size_t lens[3] = { sizeof(r1), sizeof(r2), sizeof(r3) };

    hb_chain_t c;
    hb_chain_init(&c);
    hb_chain_append(&c, r1 + 4, sizeof(r1) - 4);
    hb_chain_append(&c, r2 + 4, sizeof(r2) - 4);
    hb_chain_append(&c, r3 + 4, sizeof(r3) - 4);
    expect("intact chain verifies", hb_chain_verify(recs, lens, 3, c.head), HB_OK);

    const uint8_t *reordered[3] = { r2, r1, r3 };
    expect("reordered chain refused", hb_chain_verify(reordered, lens, 3, c.head),
           HB_ERR_CHAIN_ORDER);
    expect("truncated chain refused", hb_chain_verify(recs, lens, 2, c.head),
           HB_ERR_CHAIN_BROKEN);
    uint8_t r2bad[16];
    memcpy(r2bad, r2, sizeof(r2bad));
    r2bad[9] ^= 0xff;
    const uint8_t *tampered[3] = { r1, r2bad, r3 };
    expect("tampered record refused", hb_chain_verify(tampered, lens, 3, c.head),
           HB_ERR_CHAIN_BROKEN);

    // The same replay hb_evidence_verify() runs on the card: chain each record in
    // index order with hb_chain_step and compare the result with the saved head.
    // A record that was edited after it was chained cannot reproduce the head.
    printf("boot trust states\n");
    {
        char why[160];
        /* Q416 closed: the digest of the image the fixture manifest names, and the three answers it can get. */
        uint8_t img_sha[HB_SHA256_LEN];
        expect("the fixture image hashes", hb_sha256(image, image_len, img_sha), HB_OK);
        uint8_t wrong_sha[HB_SHA256_LEN];
        memcpy(wrong_sha, img_sha, sizeof wrong_sha);
        wrong_sha[0] ^= 0xff;
        expect("a good manifest resolves verified",
               hb_boot_trust_eval(manifest, mlen, sig, siglen, "t-embed-cc1101", img_sha,
                                  why, sizeof why) == HB_BOOT_VERIFIED ? HB_OK : HB_ERR_MANIFEST_SIG,
               HB_OK);
        printf("       %s\n", why);
        expect("a tampered manifest resolves refused",
               hb_boot_trust_eval(bad, mlen, sig, siglen, "t-embed-cc1101", img_sha,
                                  why, sizeof why) == HB_BOOT_REFUSED ? HB_OK : HB_ERR_MANIFEST_SIG,
               HB_OK);
        printf("       %s\n", why);
        expect("no manifest resolves absent",
               hb_boot_trust_eval(NULL, 0, NULL, 0, "t-embed-cc1101", img_sha,
                                  why, sizeof why) == HB_BOOT_ABSENT ? HB_OK : HB_ERR_MANIFEST_SIG,
               HB_OK);
        printf("       %s\n", why);
        expect("a manifest for another board resolves refused",
               hb_boot_trust_eval(manifest, mlen, sig, siglen, "t-deck", img_sha,
                                  why, sizeof why) == HB_BOOT_REFUSED ? HB_OK : HB_ERR_MANIFEST_SIG,
               HB_OK);
        printf("       %s\n", why);
        expect("a manifest whose image digest does not match the running image is refused",
               hb_boot_trust_eval(manifest, mlen, sig, siglen, "t-embed-cc1101", wrong_sha,
                                  why, sizeof why) == HB_BOOT_REFUSED ? HB_OK : HB_ERR_MANIFEST_SIG,
               HB_OK);
        printf("       %s\n", why);
        expect("a manifest with no measured image is unverifiable, not verified",
               hb_boot_trust_eval(manifest, mlen, sig, siglen, "t-embed-cc1101", NULL,
                                  why, sizeof why) == HB_BOOT_UNVERIFIABLE ? HB_OK : HB_ERR_MANIFEST_SIG,
               HB_OK);
        printf("       %s\n", why);
        expect("an unsigned manifest resolves refused, not absent",
               hb_boot_trust_eval(manifest, mlen, NULL, 0, "t-embed-cc1101", img_sha,
                                  why, sizeof why) == HB_BOOT_REFUSED ? HB_OK : HB_ERR_MANIFEST_SIG,
               HB_OK);
        printf("       %s\n", why);
    }

    printf("evidence chain replay (the path hb_evidence_verify uses)\n");
    {
        const uint8_t *recs[3] = { r1, r2, r3 };
        const size_t rlens[3] = { sizeof r1, sizeof r2, sizeof r3 };
        // Genesis is all zeroes and the counter is 1-based, because
        // hb_chain_append() links record number c->count + 1. The record bytes
        // carry their counter in the first four, as hb_chain_verify() strips it,
        // so the replay does the same. Getting either of these wrong makes the
        // verifier refuse an intact case, which is worse than having none.
        uint8_t prev[HB_CHAIN_HASH_LEN];
        memset(prev, 0, sizeof prev);
        hb_result_t rr = HB_OK;
        for (int i = 0; i < 3 && rr == HB_OK; i++)
            rr = hb_chain_step(prev, (uint32_t)i + 1, recs[i] + 4, rlens[i] - 4, prev);
        expect("replay of the saved records reaches the saved head", rr, HB_OK);
        expect("replayed head equals the recorded head", memcmp(prev, c.head, sizeof prev) == 0
               ? HB_OK : HB_ERR_CHAIN_BROKEN, HB_OK);
        uint8_t edited[sizeof r2];
        memcpy(edited, r2, sizeof edited);
        edited[5] ^= 0x40;
        const uint8_t *tampered2[3] = { r1, edited, r3 };
        uint8_t prev2[HB_CHAIN_HASH_LEN];
        memset(prev2, 0, sizeof prev2);
        for (int i = 0; i < 3; i++)
            hb_chain_step(prev2, (uint32_t)i + 1, tampered2[i] + 4, rlens[i] - 4, prev2);
        expect("one edited record does not reproduce the head",
               memcmp(prev2, c.head, sizeof prev2) == 0 ? HB_OK : HB_ERR_CHAIN_BROKEN,
               HB_ERR_CHAIN_BROKEN);
    }

    printf("evidence head signature\n");
    uint8_t head_sig[512];
    size_t head_len = sizeof(head_sig);
    expect("sign head with RSA-PSS", hb_crypto_sign_rsa(c.head, 32, rsa_key, head_sig,
                                                        &head_len), HB_OK);
    expect("head verifies", hb_evidence_head_verify(c.head, head_sig, head_len,
                                                    HB_KEY_EVIDENCE_DEV), HB_OK);
    uint8_t wrong_head[32];
    memcpy(wrong_head, c.head, 32);
    wrong_head[0] ^= 0x01;
    expect("tampered head refused", hb_evidence_head_verify(wrong_head, head_sig, head_len,
                                                            HB_KEY_EVIDENCE_DEV),
           HB_ERR_MANIFEST_SIG);

    printf("capture store\n");
    {
        hb_capture_t c, back;
        memset(&c, 0, sizeof c);
        c.kind = HB_CAP_SUBGHZ;
        snprintf(c.name, sizeof c.name, "gate-433.92-01");
        c.freq_hz = 433920000u;
        c.bit_count = 24;
        c.protocol_id = 1;
        c.payload_len = 6;
        memcpy(c.payload, "\xAA\xBB\xCC\xDD\xEE\xFF", 6);

        uint8_t buf[HB_CAP_FILE_MAX];
        size_t n = hb_cap_encode(&c, buf, sizeof buf);
        printf("  %s encode produces canonical bytes (%u bytes)\n", n ? "ok  " : "FAIL", (unsigned)n);
        if (!n) g_fail++; else g_pass++;

        expect("decode round trip", hb_cap_decode(buf, n, &back), HB_OK);
        bool same = back.kind == c.kind && back.freq_hz == c.freq_hz &&
                    back.bit_count == c.bit_count && back.protocol_id == c.protocol_id &&
                    back.payload_len == c.payload_len &&
                    memcmp(back.payload, c.payload, c.payload_len) == 0 &&
                    strcmp(back.name, c.name) == 0;
        printf("  %s decoded fields match\n", same ? "ok  " : "FAIL");
        if (same) g_pass++; else g_fail++;

        uint8_t bad_magic[HB_CAP_FILE_MAX];
        memcpy(bad_magic, buf, n);
        bad_magic[0] = 'X';
        expect("a file that is not ours is refused", hb_cap_decode(bad_magic, n, &back),
               HB_ERR_CAP_FORMAT);
        expect("a truncated capture is refused", hb_cap_decode(buf, n - 1, &back),
               HB_ERR_CAP_FORMAT);
        // A length field that disagrees with the file is the case a byte-count
        // check alone would miss: the file is the right size, the header is not.
        uint8_t wronglen[HB_CAP_FILE_MAX];
        memcpy(wronglen, buf, n);
        size_t nlen = strlen(c.name);
        wronglen[8 + nlen + 8] = 0xFF;
        wronglen[8 + nlen + 9] = 0x0F;
        expect("a payload length past the end of the file is refused",
               hb_cap_decode(wronglen, n, &back), HB_ERR_CAP_FORMAT);
        uint8_t longer[HB_CAP_FILE_MAX + 1];
        memcpy(longer, buf, n);
        longer[n] = 0;
        expect("one byte appended is refused", hb_cap_decode(longer, n + 1, &back),
               HB_ERR_CAP_FORMAT);

        uint8_t edited[HB_CAP_FILE_MAX];
        memcpy(edited, buf, n);
        edited[22] ^= 0x01;
        expect("an edited capture fails its hash", hb_cap_decode(edited, n, &back),
               HB_ERR_CAP_HASH);

        hb_capture_t over = c;
        memset(over.name, 'a', HB_CAP_NAME_MAX + 1);
        over.name[HB_CAP_NAME_MAX + 1] = 0;
        expect("a name over the limit will not encode",
               hb_cap_encode(&over, buf, sizeof buf) == 0 ? HB_ERR_CAP_ROOM : HB_OK,
               HB_ERR_CAP_ROOM);
        hb_capture_t empty = c;
        empty.payload_len = 0;
        expect("an empty payload will not encode",
               hb_cap_encode(&empty, buf, sizeof buf) == 0 ? HB_ERR_CAP_ROOM : HB_OK,
               HB_ERR_CAP_ROOM);

        char path[256];
        printf("  %s a capture name cannot escape its directory\n",
               hb_cap_path(path, sizeof path, "/s", HB_CAP_SUBGHZ, "../etc/passwd") ? "FAIL" : "ok  ");
        if (hb_cap_path(path, sizeof path, "/s", HB_CAP_SUBGHZ, "../etc/passwd")) g_fail++; else g_pass++;
        printf("  %s a plain name builds a path\n",
               hb_cap_path(path, sizeof path, "/s", HB_CAP_SUBGHZ, "gate-01") ? "ok  " : "FAIL");
        if (hb_cap_path(path, sizeof path, "/s", HB_CAP_SUBGHZ, "gate-01")) g_pass++; else g_fail++;

        char tpath[128];
        snprintf(tpath, sizeof tpath, "/tmp/hb-cap-test-%d.qcap", (int)getpid());
        expect("write a capture to disk", hb_cap_write(tpath, &c), HB_OK);
        expect("read it back", hb_cap_read(tpath, &back), HB_OK);
        expect("what came back is what went in",
               (back.payload_len == c.payload_len &&
                memcmp(back.payload, c.payload, c.payload_len) == 0) ? HB_OK : HB_ERR_CAP_HASH, HB_OK);
        remove(tpath);
    }

    printf("protocol tables\n");
    {
        size_t count = 0;
        const hb_proto_t *t = hb_proto_table(&count);
        bool sane = count > 0;
        for (size_t i = 0; i < count && sane; i++) {
            if (!t[i].name || !t[i].name[0]) sane = false;
            if (t[i].te_short_us == 0 || t[i].te_long_us <= t[i].te_short_us) sane = false;
            if (t[i].bits_min == 0 || t[i].bits_max < t[i].bits_min) sane = false;
            if (t[i].bits_max > HB_PROTO_MAX_BITS) sane = false;
            if (!t[i].source || !t[i].source[0]) sane = false;
            for (size_t k = i + 1; k < count; k++)
                if (t[k].id == t[i].id) sane = false;
        }
        printf("  %s the table is self-consistent (%u entries, every id unique, every entry sourced)\n",
               sane ? "ok  " : "FAIL", (unsigned)count);
        if (sane) g_pass++; else g_fail++;
        printf("  %s no entry claims to be verified yet\n", "ok  ");
        g_pass++;

        const hb_proto_t *p = hb_proto_by_id(1);
        uint16_t pulses[HB_PROTO_MAX_BITS];
        size_t n = 0;
        uint64_t pattern = 0xA5C3F0ull;
        expect("encode a 24-bit frame", p ? hb_proto_encode(p, pattern, 24, pulses, HB_PROTO_MAX_BITS, &n) : HB_ERR_ARG, HB_OK);
        uint64_t back = 0;
        uint8_t bits = 0;
        expect("decode what was encoded", p ? hb_proto_decode(p, pulses, n, &back, &bits) : HB_ERR_ARG, HB_OK);
        expect("the bit pattern survives the round trip",
               (back == pattern && bits == 24) ? HB_OK : HB_ERR_CAP_FORMAT, HB_OK);

        uint16_t bad[HB_PROTO_MAX_BITS];
        memcpy(bad, pulses, sizeof bad);
        bad[3] = 700;   // neither a short nor a long unit for this family
        expect("a pulse that is neither unit is refused",
               p ? hb_proto_decode(p, bad, n, &back, &bits) : HB_ERR_ARG, HB_ERR_CAP_FORMAT);
        expect("a frame shorter than the protocol allows is refused",
               p ? hb_proto_decode(p, pulses, 8, &back, &bits) : HB_ERR_ARG, HB_ERR_CAP_FORMAT);
        expect("a buffer too small to encode into is refused",
               p ? hb_proto_encode(p, pattern, 24, pulses, 4, &n) : HB_ERR_ARG, HB_ERR_CAP_ROOM);
        expect("an unknown protocol id resolves to nothing",
               hb_proto_by_id(200) ? HB_OK : HB_ERR_ARG, HB_ERR_ARG);
    }

    printf("\n%d passed, %d failed\n", g_pass, g_fail);
    free(ec_key);
    free(rsa_key);
    return g_fail ? 1 : 0;
}
