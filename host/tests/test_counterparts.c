// deps: ../../components/qareen/src/core/hb_interference.c ../../components/qareen/src/core/hb_c2detect.c ../../components/qareen/src/core/hb_region.c
// Defensive counterparts: interference diagnosis, C2 anomaly detection,
// region/power compliance. Logic only; no radio or hardware claim.
#include "hb_interference.h"
#include "hb_c2detect.h"
#include "hb_region.h"
#include "hb_types.h"
#include <stdio.h>
#include <string.h>
static int f_,p_;
#define CHECK(c,n) do{ if(c)p_++; else {f_++; printf("FAIL %s (line %d)\n",n,__LINE__);} }while(0)
int main(void){
    hb_interference_reset();
    hb_interference_metrics_t m; memset(&m,0,sizeof m);
    m.window_ms=10000; m.chan=6; m.noise_dbm=-95; m.occupancy_pct=10;
    m.frames=500; m.beacons_expected=100; m.beacons_heard=100;
    CHECK(hb_interference_classify(&m).cls==HB_INTF_QUIET,"quiet channel");
    m.occupancy_pct=90; m.frames=8000;
    CHECK(hb_interference_classify(&m).cls==HB_INTF_CONGESTION,"congestion decodes");
    m.noise_dbm=-60; m.fcs_errors=6000; m.beacons_heard=20;
    hb_interference_finding_t jam=hb_interference_classify(&m);
    CHECK(jam.cls==HB_INTF_LIKELY_JAMMING,"jamming signature");
    CHECK(jam.confidence_pct>=50,"jamming confidence");
    memset(&m,0,sizeof m); m.window_ms=10000; m.chan=1; m.occupancy_pct=40;
    m.frames=2000; m.deauths=300; m.beacons_expected=100; m.beacons_heard=95;
    CHECK(hb_interference_classify(&m).cls==HB_INTF_DEAUTH_ATTACK,"deauth attack distinct");
    memset(&m,0,sizeof m); m.occupancy_pct=255;
    CHECK(hb_interference_classify(&m).cls==HB_INTF_UNKNOWN,"no metrics unknown");
    CHECK(hb_interference_total()==5,"findings retained counted");
    char buf[1024]; size_t n=hb_interference_format(buf,sizeof buf);
    CHECK(n>0 && strstr(buf,"likely_jamming"),"retained format carries diagnosis");

    hb_c2_metrics_t c; memset(&c,0,sizeof c); c.window_ms=600000;
    CHECK(hb_c2_classify(&c).cls==HB_C2_QUIET,"c2 quiet");
    c.beacon_intervals=20; c.beacon_jitter_pct=5;
    c.dns_queries=100; c.dns_long_labels=80; c.dns_high_entropy=70;
    hb_c2_finding_t cf=hb_c2_classify(&c);
    CHECK(cf.cls==HB_C2_ANOMALOUS,"beaconing+DNS tunnelling anomalous");
    CHECK(strstr(cf.caveat,"metadata only"),"c2 caveat honest");
    memset(&c,0,sizeof c); c.window_ms=600000; c.rare_port_sessions=4; c.long_sessions=2;
    CHECK(hb_c2_classify(&c).cls==HB_C2_WATCH,"rare-port long session watch");

    CHECK(hb_region_current()==HB_REGION_UNKNOWN,"region defaults restrictive");
    CHECK(hb_region_channel_allowed(HB_REGION_UNKNOWN,11),"unknown allows 11");
    CHECK(!hb_region_channel_allowed(HB_REGION_UNKNOWN,12),"unknown refuses 12");
    CHECK(hb_region_channel_allowed(HB_REGION_EU,13),"EU allows 13");
    CHECK(!hb_region_channel_allowed(HB_REGION_US,12),"US refuses 12");
    CHECK(hb_region_from_code("EG")==HB_REGION_EG,"EG code");
    CHECK(hb_region_from_code("XX")==HB_REGION_UNKNOWN,"bad code fail-closed");
    CHECK(hb_region_clamp_tx_dbm(HB_REGION_UNKNOWN,30)==14,"unknown power clamped");
    CHECK(hb_region_clamp_tx_dbm(HB_REGION_EU,10)==10,"under cap unchanged");
    hb_region_declaration_t d;
    CHECK(hb_region_declaration(HB_REGION_EU,HB_PERM_RF_TX,"wifi:chan","wifi_tx",&d)
          && d.needs_scope && d.max_tx_dbm==20,"declaration four things + caps");
    CHECK(!hb_region_declaration(HB_REGION_EU,0,"wifi:chan","wifi_tx",&d),"no perms refused");
    printf("test_counterparts: %d passed, %d failed\n",p_,f_);
    return f_?1:0;
}
