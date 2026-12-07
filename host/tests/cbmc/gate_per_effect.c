#include "hb_gate.h"
int main(void) {
  { /* HB_EFFECT_SCOPED_APP */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_SCOPED_APP);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_SCOPED_APP, &in) != HB_GATE_ALLOW, "P1_SCOPED_APP refused class is not ALLOW");
    } }
  { /* HB_EFFECT_RADIO_TX */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_RADIO_TX);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_RADIO_TX, &in) != HB_GATE_ALLOW, "P1_RADIO_TX refused class is not ALLOW");
    } }
  { /* HB_EFFECT_CARD_WRITE */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_CARD_WRITE);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_CARD_WRITE, &in) != HB_GATE_ALLOW, "P1_CARD_WRITE refused class is not ALLOW");
    } }
  { /* HB_EFFECT_IR_TX */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_IR_TX);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_IR_TX, &in) != HB_GATE_ALLOW, "P1_IR_TX refused class is not ALLOW");
    } }
  { /* HB_EFFECT_ERASE */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_ERASE);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_ERASE, &in) != HB_GATE_ALLOW, "P1_ERASE refused class is not ALLOW");
    } }
  { /* HB_EFFECT_DEAUTH */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_DEAUTH);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_DEAUTH, &in) != HB_GATE_ALLOW, "P1_DEAUTH refused class is not ALLOW");
    } }
  { /* HB_EFFECT_JAM */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_JAM);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_JAM, &in) != HB_GATE_ALLOW, "P1_JAM refused class is not ALLOW");
    } }
  { /* HB_EFFECT_CRED_CAPTURE */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_CRED_CAPTURE);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_CRED_CAPTURE, &in) != HB_GATE_ALLOW, "P1_CRED_CAPTURE refused class is not ALLOW");
    } }
  { /* HB_EFFECT_FLOOD */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_FLOOD);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_FLOOD, &in) != HB_GATE_ALLOW, "P1_FLOOD refused class is not ALLOW");
    } }
  { /* HB_EFFECT_GPIO_DRIVE */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_GPIO_DRIVE);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_GPIO_DRIVE, &in) != HB_GATE_ALLOW, "P1_GPIO_DRIVE refused class is not ALLOW");
    } }
  { /* HB_EFFECT_CONSOLE_WRITE */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_CONSOLE_WRITE);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_CONSOLE_WRITE, &in) != HB_GATE_ALLOW, "P1_CONSOLE_WRITE refused class is not ALLOW");
    } }
  { /* HB_EFFECT_LOCK_SET */
    const char *cid = hb_gate_effect_claim(HB_EFFECT_LOCK_SET);
    const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : 0;
    if (cl && cl->decision == HB_DEC_REFUSED) {
        hb_gate_inputs_t in;
        __CPROVER_assert(hb_gate_eval(HB_EFFECT_LOCK_SET, &in) != HB_GATE_ALLOW, "P1_LOCK_SET refused class is not ALLOW");
    } }
  return 0;
}
