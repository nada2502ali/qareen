// deps: ../../components/qareen/src/core/hb_vault.c
#include "hb_vault.h"
#include <stdio.h>
#include <string.h>
static int f_,p_;
#define CHECK(c,n) do{ if(c)p_++; else {f_++; printf("FAIL %s\n",n);} }while(0)
int main(void){
    uint8_t key[32]; for(int i=0;i<32;i++)key[i]=(uint8_t)i;
    hb_vault_t v; hb_vault_init(&v,key);
    const char *secret="scope-token-material-123";
    CHECK(hb_vault_put(&v,"scope",(const uint8_t*)secret,strlen(secret),1000,60000)==HB_OK,"put");
    /* no plaintext at rest */
    CHECK(memcmp(v.slots[0].sealed,secret,strlen(secret))!=0,"sealed not plaintext");
    uint8_t out[64]; size_t n=0;
    CHECK(hb_vault_get(&v,"scope",out,sizeof out,&n,2000)==HB_OK && n==strlen(secret)
          && !memcmp(out,secret,n),"roundtrip");
    /* tamper fails closed and destroys entry */
    v.slots[0].sealed[0]^=1;
    CHECK(hb_vault_get(&v,"scope",out,sizeof out,&n,2000)==HB_ERR_CRYPTO,"tamper refused");
    CHECK(hb_vault_get(&v,"scope",out,sizeof out,&n,2000)==HB_ERR_ARG,"tampered entry destroyed");
    /* expiry purge + zeroize */
    CHECK(hb_vault_put(&v,"evidence",(const uint8_t*)"abc",3,1000,1000)==HB_OK,"put2");
    CHECK(hb_vault_purge_expired(&v,5000)==1,"purge expired");
    CHECK(hb_vault_get(&v,"evidence",out,sizeof out,&n,5000)==HB_ERR_ARG,"expired gone");
    /* unkeyed fails closed */
    hb_vault_t u; hb_vault_init(&u,NULL);
    CHECK(hb_vault_put(&u,"x",(const uint8_t*)"y",1,0,1000)==HB_ERR_PERM,"unkeyed put refused");
    CHECK(hb_vault_get(&u,"x",out,sizeof out,&n,0)==HB_ERR_PERM,"unkeyed get refused");
    /* delete zeroizes */
    CHECK(hb_vault_put(&v,"del",(const uint8_t*)"zzz",3,1000,60000)==HB_OK,"put3");
    CHECK(hb_vault_delete(&v,"del"),"delete");
    int nonzero=0; for(size_t i=0;i<sizeof v.slots;i++) if(((uint8_t*)v.slots)[i])nonzero=1;
    CHECK(!nonzero,"slots zeroized after delete/purge");
    printf("test_vault: %d passed, %d failed\n",p_,f_);
    return f_?1:0;
}
