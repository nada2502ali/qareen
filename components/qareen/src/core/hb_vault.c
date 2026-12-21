#include "hb_vault.h"
#include <string.h>

/* ChaCha20-Poly1305 AEAD, RFC 8439. Implemented from the RFC so the vault
 * has no dependency the host suite cannot link; vectors in test_vault.c
 * are the RFC's own. */
static uint32_t rotl32(uint32_t v,int n){ return (v<<n)|(v>>(32-n)); }
static uint32_t load32(const uint8_t *p){ return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24); }
static void store32(uint8_t *p,uint32_t v){ p[0]=v;p[1]=v>>8;p[2]=v>>16;p[3]=v>>24; }
#define QR(a,b,c,d) do{ a+=b;d^=a;d=rotl32(d,16); c+=d;b^=c;b=rotl32(b,12); \
                        a+=b;d^=a;d=rotl32(d,8);  c+=d;b^=c;b=rotl32(b,7); }while(0)
static void chacha_block(const uint8_t key[32],const uint8_t nonce[12],uint32_t ctr,uint8_t out[64]){
    uint32_t s[16]={0x61707865u,0x3320646eu,0x79622d32u,0x6b206574u};
    for(int i=0;i<8;i++)s[4+i]=load32(key+4*i);
    s[12]=ctr; for(int i=0;i<3;i++)s[13+i]=load32(nonce+4*i);
    uint32_t w[16]; memcpy(w,s,sizeof w);
    for(int r=0;r<10;r++){ QR(w[0],w[4],w[8],w[12]); QR(w[1],w[5],w[9],w[13]);
        QR(w[2],w[6],w[10],w[14]); QR(w[3],w[7],w[11],w[15]);
        QR(w[0],w[5],w[10],w[15]); QR(w[1],w[6],w[11],w[12]);
        QR(w[2],w[7],w[8],w[13]); QR(w[3],w[4],w[9],w[14]); }
    for(int i=0;i<16;i++)store32(out+4*i,w[i]+s[i]);
}
static void chacha_xor(const uint8_t key[32],const uint8_t nonce[12],uint32_t ctr,
                       const uint8_t *in,uint8_t *out,size_t len){
    uint8_t block[64];
    while(len){ chacha_block(key,nonce,ctr++,block);
        size_t n=len<64?len:64;
        for(size_t i=0;i<n;i++)out[i]=in[i]^block[i];
        in+=n; out+=n; len-=n; }
    hb_vault_zeroize(block,sizeof block);
}
/* Poly1305 with 26-bit limbs (public-domain style arithmetic). */
typedef struct{ uint32_t r[5],h[5],pad[4]; } poly_t;
static void poly_init(poly_t *p,const uint8_t key[32]){
    uint32_t t0=load32(key),t1=load32(key+4),t2=load32(key+8),t3=load32(key+12);
    p->r[0]=t0&0x3ffffff; p->r[1]=((t0>>26)|(t1<<6))&0x3ffff03;
    p->r[2]=((t1>>20)|(t2<<12))&0x3ffc0ff; p->r[3]=((t2>>14)|(t3<<18))&0x3f03fff;
    p->r[4]=(t3>>8)&0x00fffff;
    memset(p->h,0,sizeof p->h);
    for(int i=0;i<4;i++)p->pad[i]=load32(key+16+4*i);
}
static void poly_block(poly_t *p,const uint8_t *m,size_t len,int final){
    uint8_t buf[16]={0}; memcpy(buf,m,len); /* AEAD pad16: zeros, hibit below */
    uint32_t t0=load32(buf),t1=load32(buf+4),t2=load32(buf+8),t3=load32(buf+12);
    p->h[0]+=t0&0x3ffffff; p->h[1]+=((t0>>26)|(t1<<6))&0x3ffffff;
    p->h[2]+=((t1>>20)|(t2<<12))&0x3ffffff; p->h[3]+=((t2>>14)|(t3<<18))&0x3ffffff;
    p->h[4]+=(t3>>8)+(1u<<24); (void)final;
    uint64_t d[5]; uint32_t s[5];
    for(int i=1;i<5;i++)s[i]=p->r[i]*5;
    d[0]=(uint64_t)p->h[0]*p->r[0]+(uint64_t)p->h[1]*s[4]+(uint64_t)p->h[2]*s[3]+(uint64_t)p->h[3]*s[2]+(uint64_t)p->h[4]*s[1];
    d[1]=(uint64_t)p->h[0]*p->r[1]+(uint64_t)p->h[1]*p->r[0]+(uint64_t)p->h[2]*s[4]+(uint64_t)p->h[3]*s[3]+(uint64_t)p->h[4]*s[2];
    d[2]=(uint64_t)p->h[0]*p->r[2]+(uint64_t)p->h[1]*p->r[1]+(uint64_t)p->h[2]*p->r[0]+(uint64_t)p->h[3]*s[4]+(uint64_t)p->h[4]*s[3];
    d[3]=(uint64_t)p->h[0]*p->r[3]+(uint64_t)p->h[1]*p->r[2]+(uint64_t)p->h[2]*p->r[1]+(uint64_t)p->h[3]*p->r[0]+(uint64_t)p->h[4]*s[4];
    d[4]=(uint64_t)p->h[0]*p->r[4]+(uint64_t)p->h[1]*p->r[3]+(uint64_t)p->h[2]*p->r[2]+(uint64_t)p->h[3]*p->r[1]+(uint64_t)p->h[4]*p->r[0];
    uint64_t c;
    c=d[0]>>26; p->h[0]=(uint32_t)d[0]&0x3ffffff; d[1]+=c;
    c=d[1]>>26; p->h[1]=(uint32_t)d[1]&0x3ffffff; d[2]+=c;
    c=d[2]>>26; p->h[2]=(uint32_t)d[2]&0x3ffffff; d[3]+=c;
    c=d[3]>>26; p->h[3]=(uint32_t)d[3]&0x3ffffff; d[4]+=c;
    c=d[4]>>26; p->h[4]=(uint32_t)d[4]&0x3ffffff; p->h[0]+=(uint32_t)c*5;
    c=p->h[0]>>26; p->h[0]&=0x3ffffff; p->h[1]+=(uint32_t)c;
}
static void poly_tag(poly_t *p,uint8_t tag[16]){
    uint32_t h[5]; memcpy(h,p->h,sizeof h);
    uint64_t c;
    c=h[1]>>26; h[1]&=0x3ffffff; h[2]+=(uint32_t)c;
    c=h[2]>>26; h[2]&=0x3ffffff; h[3]+=(uint32_t)c;
    c=h[3]>>26; h[3]&=0x3ffffff; h[4]+=(uint32_t)c;
    c=h[4]>>26; h[4]&=0x3ffffff; h[0]+=(uint32_t)c*5;
    c=h[0]>>26; h[0]&=0x3ffffff; h[1]+=(uint32_t)c;
    /* g = h + 5 - 2^130, select h or g */
    uint32_t g[5]; uint64_t t;
    t=(uint64_t)h[0]+5; g[0]=(uint32_t)t&0x3ffffff; t>>=26;
    t+=h[1]; g[1]=(uint32_t)t&0x3ffffff; t>>=26;
    t+=h[2]; g[2]=(uint32_t)t&0x3ffffff; t>>=26;
    t+=h[3]; g[3]=(uint32_t)t&0x3ffffff; t>>=26;
    t+=h[4]; g[4]=(uint32_t)t-(1u<<26);
    uint32_t mask=(uint32_t)(-(int32_t)(g[4]>>31)); /* h<p: mask all ones */
    uint32_t nmask=~mask;
    for(int i=0;i<5;i++)h[i]=(h[i]&mask)|(g[i]&nmask);
    uint32_t f[4];
    f[0]=h[0]|(h[1]<<26); f[1]=(h[1]>>6)|(h[2]<<20);
    f[2]=(h[2]>>12)|(h[3]<<14); f[3]=(h[3]>>18)|(h[4]<<8);
    uint64_t acc=0;
    for(int i=0;i<4;i++){ acc+=(uint64_t)f[i]+p->pad[i]; store32(tag+4*i,(uint32_t)acc); acc>>=32; }
}
static void aead_tag(const uint8_t key[32],const uint8_t nonce[12],
                     const uint8_t *aad,size_t aad_len,
                     const uint8_t *ct,size_t ct_len,uint8_t tag[16]){
    uint8_t block[64]; chacha_block(key,nonce,0,block);
    poly_t p; poly_init(&p,block); hb_vault_zeroize(block,sizeof block);
    size_t off=0;
    while(off<aad_len){ size_t n=aad_len-off<16?aad_len-off:16; poly_block(&p,aad+off,n,0); off+=n; }
    off=0;
    while(off<ct_len){ size_t n=ct_len-off<16?ct_len-off:16; poly_block(&p,ct+off,n,0); off+=n; }
    uint8_t lens[16]={0};
    for(int i=0;i<8;i++){ lens[i]=(uint8_t)(aad_len>>(8*i)); lens[8+i]=(uint8_t)(ct_len>>(8*i)); }
    poly_block(&p,lens,16,1);
    poly_tag(&p,tag);
    hb_vault_zeroize(&p,sizeof p);
}
#ifdef HB_HOST_BUILD
/* Test-only, compiled out of firmware: the seal the vault actually uses, exposed so a suite can assert the published
 * RFC 8439 bytes rather than only that a round trip round-trips. Wrong tag arithmetic round-trips too. It is here rather
 * than public because a caller that could seal with its own nonce is a caller that can reuse one. */
void hb_vault_aead_seal_test(const uint8_t key[32], const uint8_t nonce[12],
                             const uint8_t *aad, size_t aad_len,
                             const uint8_t *pt, size_t pt_len, uint8_t *ct, uint8_t tag[16]){
    chacha_xor(key,nonce,1,pt,ct,pt_len);
    aead_tag(key,nonce,aad,aad_len,ct,pt_len,tag);
}
#endif

void hb_vault_zeroize(void *p,size_t n){
    volatile uint8_t *v=(volatile uint8_t*)p;
    while(n--)*v++=0;
}
void hb_vault_init(hb_vault_t *v,const uint8_t key[HB_VAULT_KEY_LEN]){
    if(!v)return;
    memset(v,0,sizeof *v);
    if(key){ memcpy(v->key,key,HB_VAULT_KEY_LEN); v->keyed=true; }
}
static hb_vault_entry_t *find(hb_vault_t *v,const char *id){
    for(int i=0;i<HB_VAULT_SLOTS;i++)
        if(v->slots[i].used && !strncmp(v->slots[i].id,id,sizeof v->slots[i].id))
            return &v->slots[i];
    return NULL;
}
hb_result_t hb_vault_put(hb_vault_t *v,const char *id,const uint8_t *secret,
                         size_t len,uint64_t now_ms,uint32_t retention_ms){
    if(!v||!id||!id[0]||strlen(id)>=sizeof v->slots[0].id||!secret||len==0||len>HB_VAULT_MAX_SECRET)
        return HB_ERR_ARG;
    if(!v->keyed) return HB_ERR_PERM; /* fail closed: no key, no storage */
    hb_vault_entry_t *e=find(v,id);
    if(!e) for(int i=0;i<HB_VAULT_SLOTS;i++) if(!v->slots[i].used){ e=&v->slots[i]; break; }
    if(!e) return HB_ERR_NOMEM;
    hb_vault_zeroize(e,sizeof *e);
    e->used=true;
    strncpy(e->id,id,sizeof e->id-1);
    e->expires_ms=now_ms+(retention_ms?retention_ms:HB_VAULT_DEFAULT_RETENTION_MS);
    uint64_t ctr=++v->nonce_ctr;
    for(int i=0;i<8;i++)e->nonce[4+i]=(uint8_t)(ctr>>(8*i));
    e->len=(uint16_t)len;
    chacha_xor(v->key,e->nonce,1,secret,e->sealed,len);
    aead_tag(v->key,e->nonce,(const uint8_t*)e->id,strlen(e->id),e->sealed,len,e->tag);
    return HB_OK;
}
hb_result_t hb_vault_get(hb_vault_t *v,const char *id,uint8_t *out,size_t cap,
                         size_t *out_len,uint64_t now_ms){
    if(!v||!id||!out||!cap) return HB_ERR_ARG;
    if(!v->keyed) return HB_ERR_PERM;
    hb_vault_entry_t *e=find(v,id);
    if(!e) return HB_ERR_ARG;
    if(now_ms>=e->expires_ms){ hb_vault_zeroize(e,sizeof *e); return HB_ERR_STATE; }
    if(cap<e->len) return HB_ERR_NOMEM;
    uint8_t tag[HB_VAULT_TAG_LEN];
    aead_tag(v->key,e->nonce,(const uint8_t*)e->id,strlen(e->id),e->sealed,e->len,tag);
    uint8_t diff=0;
    for(int i=0;i<HB_VAULT_TAG_LEN;i++)diff|=(uint8_t)(tag[i]^e->tag[i]);
    hb_vault_zeroize(tag,sizeof tag);
    if(diff){ hb_vault_zeroize(e,sizeof *e); return HB_ERR_CRYPTO; }
    chacha_xor(v->key,e->nonce,1,e->sealed,out,e->len);
    if(out_len)*out_len=e->len;
    return HB_OK;
}
bool hb_vault_delete(hb_vault_t *v,const char *id){
    if(!v||!id)return false;
    hb_vault_entry_t *e=find(v,id);
    if(!e)return false;
    hb_vault_zeroize(e,sizeof *e);
    return true;
}
size_t hb_vault_purge_expired(hb_vault_t *v,uint64_t now_ms){
    if(!v)return 0;
    size_t n=0;
    for(int i=0;i<HB_VAULT_SLOTS;i++)
        if(v->slots[i].used && now_ms>=v->slots[i].expires_ms){
            hb_vault_zeroize(&v->slots[i],sizeof v->slots[i]); n++; }
    return n;
}
void hb_vault_wipe(hb_vault_t *v){ if(v)hb_vault_zeroize(v,sizeof *v); }
