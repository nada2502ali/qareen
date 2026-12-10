// Development key generator. Production keys are made on the provisioning
// station and never leave it; this tool exists so tests and the host build have
// a keypair to work with.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "mbedtls/pk.h"
#include "mbedtls/ecp.h"
#include "mbedtls/rsa.h"
#include "mbedtls/entropy.h"
#include "mbedtls/ctr_drbg.h"

static int write_pem(const char *path, mbedtls_pk_context *pk, int pub)
{
    unsigned char buf[8192];
    int rc = pub ? mbedtls_pk_write_pubkey_pem(pk, buf, sizeof(buf))
                 : mbedtls_pk_write_key_pem(pk, buf, sizeof(buf));
    if (rc != 0) { fprintf(stderr, "pem write failed %d\n", rc); return 1; }
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return 1; }
    fputs((char *)buf, f);
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    char path[512];
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
                              (const unsigned char *)"hb-keygen", 9) != 0) return 1;

    mbedtls_pk_context ec;
    mbedtls_pk_init(&ec);
    if (mbedtls_pk_setup(&ec, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) != 0) return 1;
    if (mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(ec),
                            mbedtls_ctr_drbg_random, &drbg) != 0) return 1;
    snprintf(path, sizeof(path), "%s/test-only-manifest-signing.key.pem", dir);
    if (write_pem(path, &ec, 0)) return 1;
    snprintf(path, sizeof(path), "%s/test-only-manifest-signing.pub.pem", dir);
    if (write_pem(path, &ec, 1)) return 1;
    mbedtls_pk_free(&ec);

    mbedtls_pk_context rsa;
    mbedtls_pk_init(&rsa);
    if (mbedtls_pk_setup(&rsa, mbedtls_pk_info_from_type(MBEDTLS_PK_RSA)) != 0) return 1;
    if (mbedtls_rsa_gen_key(mbedtls_pk_rsa(rsa), mbedtls_ctr_drbg_random, &drbg,
                            3072, 65537) != 0) return 1;
    snprintf(path, sizeof(path), "%s/test-only-evidence-signing.key.pem", dir);
    if (write_pem(path, &rsa, 0)) return 1;
    snprintf(path, sizeof(path), "%s/test-only-evidence-signing.pub.pem", dir);
    if (write_pem(path, &rsa, 1)) return 1;
    mbedtls_pk_free(&rsa);

    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
    printf("wrote keys to %s\n", dir);
    return 0;
}
