# A5 MY NETWORK: study, plan, critical review

Section 5.2, A5. Job 2: "what is on my own network?" The survey's shape: after joining your own Wi-Fi, list the devices -
ARP sweep plus mDNS/SSDP discovery, vendor from OUI, DHCP hostname, and a small port probe (554, 80/443, 23, 22, 8080) to
spot cameras and badly configured devices - compare against a saved baseline and name the newcomers. Working: "9 devices,
1 new since Tuesday, 192.168.1.42 answers on 554 and 80, vendor Hikvision". Broken: client isolation or a guest VLAN
blocks ARP, so the page reads DEGRADED "joined, but this network hides its clients" and never shows an empty list as if it
were a complete one. Absent: IPv6-only networks and devices that never answer ARP; the coverage line says "IPv4 local
segment only". It is the same measurement Bruce calls Scan Hosts with none of the baseline, the explanation or the "new
since".

## What the tree has, measured

- **A join.** `hb_netmgr.c:211` calls `hb_hal_wifi_sta_config()`, the gate has `HB_EFFECT_WIFI_JOIN` for it, and the
  management page is where an operator names a network. Nothing new is needed to be on a network.
- **A vendor table.** `hb_oui.c`, 48 prefixes from the IEEE MA-L registry, with the local-bit rule. A5 reuses it.
- **A card store.** `hb_store.h` has the card path (`hb_store_sync_dir`, room/usage figures) and the file pages use it.
- **Findings and records.** `hb_findings.c` and `hb_finding_record.c` are the writer all three defensive pages share.

## What the tree does not have, measured

- **No outbound connection, anywhere.** Measured again on 2026-12-31: there is no `socket(`, no `getaddrinfo`, no mDNS,
  no SSDP and no ARP read in `components/`. This paragraph said "no socket, anywhere" and "no lwIP include", and both
  halves are now wrong in a way worth keeping: `net/hb_web.c` includes `esp_http_server.h` and `net/hb_netmgr.c` includes
  `esp_netif.h`, so the device image already links lwIP and a server runs on the management access point. What the tree
  has never done is open a connection *outward* - every network path today is inbound, answered by a server the device
  runs on a network it also runs. A5's socket is the first client socket in the tree; it is not the first network code,
  and the dependency it needs is already in the image.
- **No device baseline.** `hb_baseline.h` is RAM-only, holds networks rather than devices, and says of itself: "nothing
  in the tree calls it, so the baseline is a constant for the life of the boot". "1 new since Tuesday" cannot be said by
  a store that forgets at reset.
- **No effect row for a probe.** `hb_effect_id.h` has `HB_EFFECT_RADIO_RX` (passive, names no target, allowed with no
  scope) and `HB_EFFECT_WIFI_JOIN`. A TCP connect to `192.168.1.42:554` is neither: it acts on a host, so it has a
  target, and the file records that this tree refused to invent targets for `radio_rx` because "a target that does not
  exist is a record it refuses to write".

## The effect, decided

`HB_EFFECT_NET_PROBE`, its own row, target = the joined network as the join declared it, recorded per connect, and never
available on a network the device has not joined. The page names the network it is probing, in words, on every state.

Three alternatives were considered and two of them are refusals:

- **Covered by `HB_EFFECT_WIFI_JOIN`.** Refused. A join is the device acting as a client of a network; a connect acts on
  another host inside it. One row for both would make the record say "joined" about a probe, which is the record naming
  the wrong act - the same defect as a verdict with no reading.
- **Folded into `HB_EFFECT_RADIO_RX`.** Refused, and the tree already said why: `radio_rx` names no target because
  listening acts on nothing, and "refusing a scan of a network outside the scope would need a target invented for it,
  which is the record this tree refuses to write". A connect is the opposite case - it has a target that exists - so
  giving it a targetless row would be the same invention in the other direction.
- **A row with the joined subnet as its target.** Accepted. The target is read from the interface the join produced, not
  typed by anyone, so it is a fact the device established rather than a value a caller supplied.

Two bounds make it defence rather than scanning, and both are numbers in the code and on the page: only the ports the
detection needs (554, 80, 443, 23, 22, 8080 - and nothing else, because a port list that grows is a scanner), and a
stated rate limit, because a device that quietly walks a /24 every few seconds is doing something the person holding it
did not ask for.

## Plan, in the order the dependencies allow

1. **The effect row**, as decided above: `HB_EFFECT_NET_PROBE` with the joined subnet as its target, in the gate's
   authority and target tables, refused before a join. The refusal is a decision, not a silence: the gate writes its
   refusal record like any other decision, the page names the reason it was refused (no join, or a scope that does not
   cover the subnet the join produced), and the console's log line carries the same words. A probe that declines to run
   and says nothing is indistinguishable from a probe that ran and found nothing, which is the state this page exists to
   make impossible.
2. **A socket layer behind the HAL**, not in an app: `hb_hal_net_*` with a connect, an ARP read and a resolver, each
   behind the gate, so the host build can stub them and the device build is the only place a real socket exists. The host
   answers from a fixture with three cases, and the suite proves each one: a connect the network refuses, a connect that
   times out, and a port that answers. Those three are the whole vocabulary the page's sentence needs - "refused",
   "no answer in N ms", and "answers on 554" - and a fixture that can only produce the third would let the first two
   ship untested.
3. **The device inventory**: address, vendor from `hb_oui`, hostname from DHCP or mDNS when it answers, and the four
   ports as a flag rather than a score. One row per device, ordered by address.
4. **The baseline on the card**, with the boot id and the date in the record, so "new since" is a claim about a file the
   page names rather than a word the page keeps.
5. **The page**, with the coverage line on every state and DEGRADED when the sweep hears nothing back.

## Critical review

- **The empty list is the dangerous state.** A guest VLAN, client isolation or an AP that drops broadcast gives zero
  answers, which looks exactly like an empty network. The page must separate "I asked and nobody answered" from "there is
  nothing there", and only a probe that knows how many requests it sent can say which. The first sentence of the page's
  design is that count, not the list.
- **A port that answers is not a camera.** 554 open is a fact; "Hikvision" is an inference from the OUI and the port
  together. The row says what answered, and the tier language A7 uses is the model: the vendor is High, the port is a
  Medium, the pair together is what the sentence claims.
- **The baseline is the feature and the risk.** A baseline on the card is a list of the devices in someone's home; it
  must be a file the operator can delete from the files page, and its record must say when it was written. A baseline
  that silently keeps growing is a surveillance log the user did not ask for.
- **IPv6 and silent devices are absent, not broken.** The coverage line says "IPv4 local segment only" on every state.
- **A probe that scans the wrong network is the one real hazard.** The gate's target must be the subnet the join
  produced, read from the interface rather than typed, and the record must carry the CIDR it actually probed.

## What ships, and what this document is not

Nothing ships from this document. It is the study, the plan and the critical review; the effect is decided and recorded
here, and the socket layer, the inventory, the card baseline and the page follow it in that order. The tree says nothing
about A5 today beyond the survey's own sentence, and this file exists so that the next commit is the answer to a
question rather than the question.

## What the page must say it cannot see, in the page's own words

The coverage line is on every state, not only the empty one, because the states where it matters most are the ones with
rows in them: "IPv4 local segment only - a device that never answers ARP is not listed, and an IPv6-only network is not
seen at all." The DEGRADED state is the one the count exists for: the page prints how many requests it sent and how many
answered, so "I asked forty times and nobody answered" and "there is nothing here" are different sentences. A guest VLAN
or client isolation produces the first, and a page that showed the second would be the same class of claim this week has
been closing everywhere else: a verdict the instrument did not earn.
