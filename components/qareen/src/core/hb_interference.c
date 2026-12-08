#include "hb_interference.h"
#include <stdio.h>
#include <string.h>

static hb_interference_finding_t s_ring[HB_INTF_RETAINED];
static size_t s_head, s_count;
static uint32_t s_total;

void hb_interference_reset(void){ memset(s_ring,0,sizeof s_ring); s_head=s_count=0; s_total=0; }
uint32_t hb_interference_total(void){ return s_total; }
const char *hb_interference_class_name(hb_interference_class_t c){
    switch(c){case HB_INTF_QUIET:return "quiet";case HB_INTF_CONGESTION:return "congestion";
    case HB_INTF_LIKELY_JAMMING:return "likely_jamming";case HB_INTF_DEAUTH_ATTACK:return "deauth_attack";
    default:return "unknown";}
}
static void retain(const hb_interference_finding_t *f){
    s_ring[s_head]=*f; s_head=(s_head+1)%HB_INTF_RETAINED;
    if(s_count<HB_INTF_RETAINED)s_count++;
    if(s_total<UINT32_MAX)s_total++;
}
size_t hb_interference_retained(hb_interference_finding_t *out,size_t max){
    if(!out||!max)return 0;
    size_t n=s_count<max?s_count:max;
    size_t start=(s_head+HB_INTF_RETAINED-s_count)%HB_INTF_RETAINED;
    for(size_t i=0;i<n;i++)out[i]=s_ring[(start+i)%HB_INTF_RETAINED];
    return n;
}
hb_interference_finding_t hb_interference_classify(const hb_interference_metrics_t *m){
    hb_interference_finding_t f; memset(&f,0,sizeof f);
    f.cls=HB_INTF_UNKNOWN;
    if(!m||m->window_ms==0){ snprintf(f.reason,sizeof f.reason,"no window measured"); retain(&f); return f; }
    f.chan=m->chan;
    uint32_t secs=m->window_ms/1000; if(!secs)secs=1;
    uint32_t deauth_rate=m->deauths/secs;
    uint32_t total_frames=m->frames+m->fcs_errors;
    uint32_t fcs_pct=total_frames? (uint32_t)((uint64_t)m->fcs_errors*100/total_frames):0;
    uint32_t beacon_loss_pct=0;
    if(m->beacons_expected>m->beacons_heard)
        beacon_loss_pct=(uint32_t)((uint64_t)(m->beacons_expected-m->beacons_heard)*100/m->beacons_expected);
    bool noise_high = m->noise_dbm!=0 && m->noise_dbm>-75;
    bool occ_known = m->occupancy_pct<=100;
    bool occ_high = occ_known && m->occupancy_pct>=80;

    if(deauth_rate>=5){
        f.cls=HB_INTF_DEAUTH_ATTACK; f.confidence_pct=deauth_rate>=20?90:70;
        snprintf(f.reason,sizeof f.reason,"%u deauth/s heard; frames still decode",(unsigned)deauth_rate);
    } else if((noise_high||occ_high) && beacon_loss_pct>=50 && fcs_pct>=30){
        /* Energy present, known beacons vanishing, decodable frames failing:
         * the jamming signature. Congestion keeps beacons and decodes. */
        f.cls=HB_INTF_LIKELY_JAMMING; f.confidence_pct=80;
        snprintf(f.reason,sizeof f.reason,"energy high, beacon loss %u%%, FCS %u%%",
                 (unsigned)beacon_loss_pct,(unsigned)fcs_pct);
    } else if(occ_high || (m->frames/secs)>=400){
        f.cls=HB_INTF_CONGESTION; f.confidence_pct=occ_known?75:55;
        snprintf(f.reason,sizeof f.reason,"channel busy but frames decode, beacon loss %u%%",
                 (unsigned)beacon_loss_pct);
    } else if(!occ_known && m->noise_dbm==0 && total_frames==0){
        f.cls=HB_INTF_UNKNOWN; f.confidence_pct=0;
        snprintf(f.reason,sizeof f.reason,"no metrics exposed by HAL in this window");
    } else {
        f.cls=HB_INTF_QUIET; f.confidence_pct=70;
        snprintf(f.reason,sizeof f.reason,"occupancy and error rates within quiet bounds");
    }
    retain(&f);
    return f;
}
size_t hb_interference_format(char *out,size_t cap){
    if(!out||!cap)return 0;
    hb_interference_finding_t items[HB_INTF_RETAINED];
    size_t n=hb_interference_retained(items,HB_INTF_RETAINED);
    size_t w=0;
    for(size_t i=0;i<n;i++){
        int k=snprintf(out+w,cap-w,"interference chan=%u class=%s conf=%u reason=%s\n",
            items[i].chan,hb_interference_class_name(items[i].cls),
            items[i].confidence_pct,items[i].reason);
        if(k<0)break;
        if((size_t)k>=cap-w){ w=cap-1; break; }
        w+=(size_t)k;
    }
    out[w<cap?w:cap-1]=0;
    return w;
}
