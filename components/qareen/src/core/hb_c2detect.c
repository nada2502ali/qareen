#include "hb_c2detect.h"
#include <stdio.h>
#include <string.h>

const char *hb_c2_class_name(hb_c2_class_t c){
    switch(c){case HB_C2_QUIET:return "quiet";case HB_C2_WATCH:return "watch";
    case HB_C2_ANOMALOUS:return "anomalous";default:return "unknown";}
}
hb_c2_finding_t hb_c2_classify(const hb_c2_metrics_t *m){
    hb_c2_finding_t f; memset(&f,0,sizeof f);
    snprintf(f.caveat,sizeof f.caveat,"metadata only; payloads not seen");
    if(!m||m->window_ms==0){ f.cls=HB_C2_UNKNOWN;
        snprintf(f.reason,sizeof f.reason,"no window measured"); return f; }
    unsigned score=0; char why[80]=""; size_t w=0;
    #define ADD(points,txt) do{ score+=(points); \
        if(w<sizeof why){ int k=snprintf(why+w,sizeof why-w,"%s%s",w?"; ":"",txt); \
        if(k>0)w+=(size_t)k; } }while(0)
    if(m->beacon_intervals>=5 && m->beacon_jitter_pct<=10) ADD(35,"clockwork beaconing");
    else if(m->beacon_intervals>=5 && m->beacon_jitter_pct<=25) ADD(18,"periodic contacts");
    if(m->dns_queries>=20 && m->dns_long_labels*2>=m->dns_queries) ADD(25,"long DNS labels");
    if(m->dns_queries>=20 && m->dns_high_entropy*2>=m->dns_queries) ADD(20,"high-entropy DNS");
    if(m->rare_port_sessions>=3 && m->long_sessions>=1) ADD(25,"rare-port long session");
    if(m->sessions>=10 && m->distinct_dst<=2 && m->bytes_out>m->bytes_in*4 && m->bytes_out>0)
        ADD(15,"one-destination upload skew");
    #undef ADD
    if(score>100)score=100;
    f.score=(uint8_t)score;
    f.cls = score>=50?HB_C2_ANOMALOUS : score>=25?HB_C2_WATCH : HB_C2_QUIET;
    snprintf(f.reason,sizeof f.reason,"%s",why[0]?why:"no anomalous pattern in window");
    return f;
}
