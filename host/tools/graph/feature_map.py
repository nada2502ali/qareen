import json,os,re,collections
import sys
ROOT=os.environ.get('FM_ROOT',''); DUMP=os.environ.get('FM_DUMP','')
if not ROOT or not DUMP:
    sys.exit('MISSING: set FM_ROOT (tree) and FM_DUMP (dir holding methods/edges/resources.tsv)')
APPS=os.path.join(ROOT,'components/qareen/src/apps')
methods=set()
for line in open(os.path.join(DUMP,'methods.tsv'),errors='ignore'):
    p=line.rstrip('\n').split('\t')
    if len(p)>=2: methods.add(p[0])
features=[]
for f in sorted(os.listdir(APPS)):
    if not f.startswith('app_') or not f.endswith('.c'): continue
    txt=open(os.path.join(APPS,f),errors='ignore').read()
    m=re.search(r'\.id\s*=\s*"([^"]+)"[^;]*?\.name\s*=\s*"([^"]+)"',txt,re.S)
    if not m: continue
    ptrs={k:re.search(r'\.%s\s*=\s*(\w+)'%k,txt).group(1) for k in ('view','start','stop','tick') if re.search(r'\.%s\s*=\s*(\w+)'%k,txt)}
    features.append({'id':m.group(1),'name':m.group(2),'file':os.path.relpath(os.path.join(APPS,f),ROOT),'ptrs':ptrs,'register':'hb_app_%s_register'%m.group(1)})
calls=collections.defaultdict(set); idx=collections.defaultdict(set)
for line in open(os.path.join(DUMP,'edges.tsv'),errors='ignore'):
    p=line.rstrip('\n').split('\t')
    if len(p)<4: continue
    cn,cf,tn,tf=p[0],p[1],p[2],p[3]
    if cf=='<empty>' or tn not in methods: continue
    calls[(cf,cn)].add((tn,tf)); idx[tn].add(tf)
def resolve(tn,tf):
    if tf not in ('?','<empty>','') and tf.startswith('components'): return (tf,tn)
    fs={x for x in idx.get(tn,set()) if x.startswith('components')}
    return (next(iter(fs)),tn) if len(fs)==1 else None
RES={}
for line in open(os.path.join(DUMP,'resources.tsv'),errors='ignore'):
    p=line.rstrip('\n').split('\t')
    if len(p)<4: continue
    RES.setdefault((p[2].rsplit(':',1)[0],p[1]),set()).add((p[0],p[3]))
def classify(api,args):
    a=api.lower()
    if a.startswith('spi_') or a.startswith('esp_lcd_new_panel_io_spi'): return 'SPI2'
    if a.startswith('i2c_'): return 'I2C0'
    if a.startswith('gpio_'):
        return 'GPIO'
    if a.startswith('adc_'): return 'ADC1'
    if a.startswith('uart'): return 'UART0'
    if a.startswith('nvs_'): return 'NVS flash'
    if a in ('fopen','fclose','fwrite','fread','rename','remove','mkdir') or a.startswith(('esp_vfs_fat','ff_')): return 'FAT/storage'
    if a.startswith(('xsemaphore','xtask')) or a=='vtaskdelay': return 'FreeRTOS sync'
    if a.startswith(('malloc','calloc','realloc','free','strdup','heap_caps')): return 'heap'
    if a.startswith(('esp_wifi','esp_netif','esp_event')): return 'Wi-Fi stack'
    if a.startswith('hb_hal_radio_'): return 'radio arbiter'
    if a.startswith('hb_lock_'): return 'PIN lock store'
    if a.startswith('hb_gate_check'): return 'effect gate'
    if a.startswith('hb_effect_run'): return 'effect gate'
    if a.startswith(('ledc_','gptimer_','rmt_')): return 'timer/PWM/RMT'
    if a in ('esp_timer_get_time','esp_read_mac'): return 'system'
    return None
def mod(f):
    f=f.replace('components/qareen/','')
    d,b=os.path.dirname(f),os.path.basename(f)
    for k in ('ui','core','apps','interfaces','net','boards'):
        if d.endswith(k): return k+'/'+b
    return f
out={}
for ft in features:
    seeds={(ft['file'],fn) for fn in ft['ptrs'].values()}; seeds.add((ft['file'],ft['register']))
    for line in open(os.path.join(DUMP,'methods.tsv'),errors='ignore'):
        p=line.rstrip('\n').split('\t')
        if len(p)>=2 and p[1].rsplit(':',1)[0]==ft['file']: seeds.add((ft['file'],p[0]))
    depth={s:0 for s in seeds}; q=list(seeds)
    while q:
        cur=q.pop(0); d=depth[cur]
        if d>=6: continue
        for tn,tf in calls.get(cur,()):
            n=resolve(tn,tf)
            if n and (n not in depth or depth[n]>d+1): depth[n]=d+1; q.append(n)
    md={}
    for (f,n),d in depth.items():
        m=mod(f); md[m]=min(md.get(m,99),d)
    rd={}
    for k,d in depth.items():
        for api,args in RES.get(k,()):
            r=classify(api,args)
            if r: rd[r]=min(rd.get(r,99),d)
    ui=sorted({n for (f,n),d in depth.items() if d<=2 and (mod(f).startswith('ui/') or re.search(r'_(screen|card|panel|view|list|draw|box)$',n)) and re.search(r'^(hb_ui|hb_widgets|hb_theme|hb_appbox|hb_toolkit|screen)',n)})
    out[ft['id']]={'name':ft['name'],'own':ft['file'],'module_depth':md,'resources':rd,
        'files':sorted({f for f,_ in depth}),'funcs':len(depth),'screens':ui}
json.dump(out,open(os.path.join(DUMP,'features.json'),'w'),indent=1)
print('%-9s %-15s %4s %4s | %s'%('id','name','file','func','hardware (depth)'))
for fid,v in sorted(out.items(),key=lambda x:-len(x[1]['files'])):
    print('%-9s %-15s %4d %4d | %s'%(fid,v['name'][:15],len(v['files']),v['funcs'],
        ', '.join('%s@%d'%(r,d) for r,d in sorted(v['resources'].items(),key=lambda x:(x[1],x[0])))))
print('\n%-22s %s'%('module','features reaching it (depth)'))
for key in ['interfaces/hb_hal_board.c','interfaces/hb_hal_wifi.c','interfaces/hb_radio.c','interfaces/hb_hal_input.c','interfaces/hb_hal_power.c','interfaces/hb_hal_storage.c','ui/hb_ui.c','ui/hb_theme.c','ui/hb_widgets.c','ui/hb_appbox.c','ui/hb_toolkit.c','core/hb_app.c','core/hb_gate.c','core/hb_effect.c','core/hb_log.c','core/hb_evidence.c','core/hb_scope.c','core/hb_claim.c','net/hb_netmgr.c','core/hb_config.c','core/hb_task.c']:
    u=sorted([(v['module_depth'][key],f) for f,v in out.items() if key in v['module_depth']])
    print('  %-24s %2d  %s'%(key,len(u),' '.join('%s@%d'%(f,d) for d,f in u)))
