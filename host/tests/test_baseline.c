// deps: ../../components/qareen/src/core/hb_baseline.c ../../components/qareen/src/core/hb_detect.c ../../components/qareen/src/core/hb_rsn.c ../../components/qareen/src/core/hb_effect.c ../../components/qareen/src/core/hb_log.c ../tests/stub_hal.c
// Baseline proof escaping: the proof value is interpolated into a JSON
// record, so every escape it emits must be valid JSON.
#include "hb_baseline.h"
#include "hb_detect.h"
#include "hb_gate.h"
/* Host stub: body proof only; gate path is proven in test_gate. */
hb_gate_decision_t hb_gate_check_target(hb_effect_t e,uint32_t t,hb_authority_t a){(void)e;(void)t;(void)a;return HB_GATE_ALLOW;}
hb_gate_decision_t hb_gate_check(hb_effect_t e,hb_authority_t a){return hb_gate_check_target(e,0,a);}
hb_gate_decision_t hb_gate_check_desc(hb_effect_t e,hb_authority_t a,const char *d){(void)d;return hb_gate_check_target(e,0,a);}
#include <stdio.h>
#include <string.h>
static int f_,p_;
#define CHECK(c,n) do{ if(c)p_++; else {f_++; printf("FAIL %s (line %d)\n",n,__LINE__);} }while(0)
int main(void){
    hb_detect_reset();
    const uint8_t bssid[6]={0xaa,0xbb,0xcc,0xdd,0xee,0xff};
    /* SSID with slash, quote and a control character. */
    const char *ssid="a/b\"c\x01" "d";
    hb_baseline_change_t ch={ .ssid=ssid, .sec=HB_CLASS_WPA2_PSK, .bssid=bssid, .forget=false };
    hb_effect_proof_t proof; memset(&proof,0,sizeof proof);
    CHECK(hb_baseline_body(&ch,&proof)==HB_OK,"baseline add body");
    CHECK(strstr(proof.value,"a\\/b\\\"c\\u0001d")!=NULL,"slash quote control escaped as JSON");
    CHECK(strstr(proof.value,"\\x")==NULL,"no invalid \\x escape");
    CHECK(strstr(proof.value,"aa:bb:cc:dd:ee:ff/")==proof.value,"bssid first in proof");
    printf("test_baseline: %d passed, %d failed (proof=%s)\n",p_,f_,proof.value);
    return f_?1:0;
}
