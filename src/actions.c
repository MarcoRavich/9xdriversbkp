#include "advanced.h"
static HANDLE create_report(const char *name) { char path[260]; HANDLE h; if(!path_join(path,g.run,name)) return 0; h=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0); if(h==INVALID_HANDLE_VALUE) { report_error("RAPPORTO_NON_CREATO",path,GetLastError()); return 0; } return h; }
static int close_report(HANDLE h) { int ok=FlushFileBuffers(h); if(!CloseHandle(h)) ok=0; if(!ok) g.fatal=1; return ok; }
static int finish_report(const char *prefix,const char *state) {
 char name[16],dest[260],p[260]; U32 id=g.run_id;
 if(!path_join(p,g.run,"STATO.TXT")||!write_bytes_new(p,state,slen(state))) return 0;
 scopy(name,sizeof(name),prefix); name[3]=(char)('0'+id/1000); name[4]=(char)('0'+id/100%10); name[5]=(char)('0'+id/10%10); name[6]=(char)('0'+id%10); name[7]=0;
 if(!path_join(dest,g.outbase,name)||!path_join(p,g.run,"IN_CORSO.TXT")||!DeleteFileA(p)) return 0;
 if(!MoveFileA(g.run,dest)) { const char *s="FINALIZZAZIONE NON RIUSCITA\r\n"; write_bytes_new(p,s,slen(s)); return 0; }
 scopy(g.run,sizeof(g.run),dest); scopy(g.result,sizeof(g.result),dest); return 1;
}
static int list_devices(void) {
 Device *d; HANDLE h=0; int result=EXIT_ERROR;
 if(!g.devices) { enumerate_devices(); enrich_devices(); apply_filters(); }
 if(g.preview) return g.cancel?EXIT_CANCEL:g.fatal?EXIT_ERROR:g.warnings?EXIT_PARTIAL:EXIT_OK;
 if(g.fatal||g.cancel||!allocate_run(g.outbase,"LST")) goto done;
 h=create_report("DRIVERS.CSV"); g.inventory=create_report("DEVICES.CSV"); if(!h||!g.inventory) goto done;
 { const char *r[]={"ID","Selezionato","Chiave_classe","Classe","Descrizione","Fornitore_dichiarato","Data","Versione","INF","Sezione","Hardware_ID"}; csv_row(h,r,11); }
 for(d=g.devices;d&&!g.cancel;d=d->next) { char id[16]; const char *r[]={id,d->selected?"SI":"NO",d->key,d->class_name,d->description,d->provider,d->date,d->version,d->infname,d->section,d->hardware}; number(d->id,id); csv_row(h,r,11); }
 write_inventory(); if(!close_report(h)) { h=0; goto done; } h=0;
 if(!close_report(g.inventory)) { g.inventory=0; goto done; } g.inventory=0;
 if(!g.fatal&&!g.cancel&&finish_report("LST","INVENTARIO - NON E' UN BACKUP")) result=g.warnings?EXIT_PARTIAL:EXIT_OK;
 done: if(h) CloseHandle(h); if(g.inventory) CloseHandle(g.inventory); g.inventory=0; finish_resources(); return g.cancel?EXIT_CANCEL:g.fatal?EXIT_ERROR:result;
}
static int hardware_match(const char *a,const char *b) {
 const char *p=a; while(*p) { char one[1024]; U32 n=0; const char *q=b;
  while(*p&&*p!='|') { if(n+1<sizeof(one)) one[n++]=*p; ++p; } one[n]=0; if(*p) ++p;
  if(!n) continue;
  while(*q) { char two[1024]; U32 m=0; while(*q&&*q!='|') { if(m+1<sizeof(two)) two[m++]=*q; ++q; } two[m]=0; if(*q) ++q; if(same(one,two)) return 1; }
 }
 return 0;
}
static Device *find_device_id(const char *id) { Device *d; char n[16],name[20]; for(d=g.devices;d;d=d->next) { number(d->id,n); scopy(name,sizeof(name),"D"); scat(name,sizeof(name),n); if(same(name,id)) return d; } return 0; }
int prepare_restore(const char *root,const char *dest) {
 BackupManifest *m=0; ManifestPackage *p; ManifestFile *f; Device *targets=0,*targetlast=0,*d; HANDLE reportfile=0,instructions=0,filesreport=0; int verified,result=EXIT_ERROR; U32 target_minor=g.os_minor;
 m=read_portable_manifest(root); if(!m) return EXIT_ERROR; verified=verify_manifest(m);
 if(verified==EXIT_ERROR||verified==EXIT_CANCEL) goto done;
 if(verified==EXIT_PARTIAL&&!opt.allow_partial) { notify("Preparazione NON eseguita: backup parziale. Esaminare i rapporti; usare /allow-partial solo dopo verifica manuale."); result=EXIT_PARTIAL; goto done; }
 release_devices(); g.devicecount=0;
 if(g.host_compatible) { g.include_orphans=0; enumerate_devices(); enrich_devices(); if(g.fatal) goto done; targets=g.devices; targetlast=g.last; g.devices=g.last=0; g.devicecount=0; }
 for(p=m->pkgs;p;p=p->next) {
  U32 id=0; const char *s=p->id+1; while(*s) id=id*10+(unsigned)(*s++-'0');
  d=mem_alloc(sizeof(*d)); if(!d) goto done; d->id=id; d->linked=*p->hardware!=0;
  scopy(d->key,sizeof(d->key),p->key); scopy(d->class_name,sizeof(d->class_name),p->class_name); scopy(d->description,sizeof(d->description),p->description);
  scopy(d->provider,sizeof(d->provider),p->provider); scopy(d->date,sizeof(d->date),p->date); scopy(d->version,sizeof(d->version),p->version); scopy(d->infname,sizeof(d->infname),p->inf);
  scopy(d->section,sizeof(d->section),p->section); scopy(d->hardware,sizeof(d->hardware),p->hardware); scopy(d->state,sizeof(d->state),p->state);
  if(g.last) g.last->next=d; else g.devices=d; g.last=d; ++g.devicecount;
 }
 apply_filters(); if(!g.selected_count) { notify("Nessun pacchetto corrisponde ai filtri di preparazione."); result=EXIT_USAGE; goto done; }
 scopy(g.outbase,sizeof(g.outbase),dest); if(!allocate_run(dest,"PRE")) goto done;
 g.buffer=mem_alloc(16384); if(!g.buffer) goto done;
 reportfile=create_report("RIPRISTINO.CSV"); instructions=create_report("RIPRISTINO.TXT"); filesreport=create_report("PREPARAZIONE_FILE.CSV"); if(!reportfile||!instructions||!filesreport) goto done;
 { const char *r[]={"ID","Percorso_relativo","Esito","Byte_attesi","SHA256_atteso"}; csv_row(filesreport,r,5); }
 { const char *r[]={"ID","Chiave_classe","Descrizione","Stato_sorgente","Hardware_destinazione","OS_sorgente","OS_destinazione","INF_relativo"}; csv_row(reportfile,r,8); }
 write_text(instructions,"PREPARAZIONE ASSISTITA - NESSUNA INSTALLAZIONE ESEGUITA\r\n\r\n");
 write_text(instructions,"Verificare il supporto su un clone sacrificabile prima di usare i pacchetti.\r\nNon copiare manualmente tutti i SYS/DLL/VXD in Windows. Non importare\r\nchiavi di registro. Non avviare indiscriminatamente gli INF.\r\n\r\n");
 write_text(instructions,"Per ogni dispositivo: verificare sistema operativo, versione del driver e\r\nidentificativi hardware. In Gestione periferiche selezionare il dispositivo\r\ne il percorso Aggiorna driver/Disco driver previsto dal sistema, indicando\r\nl'INF sotto Dn\\PACKAGE. Potrebbero servire il CD di Windows o il setup\r\ndel produttore. Validare il funzionamento anche dopo il riavvio.\r\n\r\n");
 write_text(instructions,"La corrispondenza di un Hardware ID e' solo un indizio, non una convalida\r\nd'installazione; il registro puo' contenere periferiche disconnesse.\r\nI candidati AMBIG non vengono inclusi nei pacchetti preparati.\r\nConsultare RIPRISTINO.CSV, PREPARAZIONE_FILE.CSV e STATO.TXT.\r\nI rapporti originali disponibili sono in DIAGNOSTICA_SORGENTE.\r\nFILES.CSV elenca le richieste mancanti/ambigue del backup originale;\r\nse assente, la lista esatta delle richieste non e' ricostruibile dal solo\r\nmanifest. Non interpretare tale assenza come assenza di problemi.\r\n\r\n");
 for(p=m->pkgs;p;p=p->next) {
  char folder[260],inf[260],os[32],n[16]; const char *match="NON_CONFERMATO"; Device *live;
  d=find_device_id(p->id); if(!d||!d->selected) continue;
  for(live=targets;live;live=live->next) if(hardware_match(p->hardware,live->hardware)) { match="HARDWARE_ID_CORRISPONDENTE_NON_COLLAUDATO"; break; }
  if(!g.host_compatible) match="SISTEMA_DESTINAZIONE_NON_WIN9X";
  number(target_minor,n); scopy(os,sizeof(os),"9x-4."); scat(os,sizeof(os),n); if(!g.host_compatible) scopy(os,sizeof(os),"NON_WIN9X");
  if(!path_join(folder,p->id,"PACKAGE")||!path_join(inf,folder,base_name(p->inf))) goto done;
  { const char *r[]={p->id,p->key,p->description,p->state,match,m->os,os,inf}; csv_row(reportfile,r,8); }
  write_text(instructions,p->description); write_text(instructions,"\r\n  "); write_text(instructions,inf); write_text(instructions,"\r\n  "); write_text(instructions,match); write_text(instructions,"\r\n");
  if(!same(m->os,os)) write_text(instructions,"  ATTENZIONE: sistema operativo sorgente diverso/non confermato.\r\n");
 }
 /* Preserve verified original diagnostics: missing requests are not invented
    from the manifest, which inventories existing files only. */
 for(f=m->first;f&&!g.cancel&&!g.fatal;f=f->next) {
  char source[260]={0},target[260]={0},sha[65],relative[260],bytes[16]; U32 size=0,crc; int copied=0,diagnostic=0,ok;
  if(same(f->owner,"-")) {
   diagnostic=same(f->path,"FILES.CSV")||same(f->path,"DRIVERS.CSV")||same(f->path,"DEVICES.CSV")||same(f->path,"LOG.TXT")||same(f->path,"SINTESI.TXT");
   if(!diagnostic||!path_join(relative,"DIAGNOSTICA_SORGENTE",f->path)) continue; d=0;
  } else {
   const char *rel=f->path+slen(f->owner); d=find_device_id(f->owner);
   if(!d||!d->selected) continue;
   if(!starts(rel,"\\PACKAGE\\")) { const char *row[]={f->owner,f->path,"ESCLUSO_NON_PACKAGE","",""}; csv_row(filesreport,row,5); continue; }
   scopy(relative,sizeof(relative),f->path);
  }
  ok=path_join(source,root,f->path)&&path_join(target,g.run,relative)&&(copied=copy_verified(source,target,&size,&crc))&&sha_file(target,&size,sha)&&size==f->size&&same(sha,f->sha);
  if(!ok) { ++g.missing; if(d) scopy(d->state,sizeof(d->state),"PARZIALE"); report("PREPARAZIONE_FILE_FALLITA",f->path); if(copied==1) DeleteFileA(target); }
  number(f->size,bytes); { const char *row[]={f->owner,relative,ok?(diagnostic?"DIAGNOSTICA_VERIFICATA":"COPIATO_VERIFICATO"):"FALLITO",bytes,f->sha}; csv_row(filesreport,row,5); }
 }
 if(!close_report(filesreport)) { filesreport=0; goto done; } filesreport=0;
 if(!close_report(reportfile)) { reportfile=0; goto done; } reportfile=0;
 if(!close_report(instructions)) { instructions=0; goto done; } instructions=0;
 g.os_minor=same(m->os,"9x-4.90")?90:same(m->os,"9x-4.10")?10:0;
 if(!g.fatal) {
  const char *state=g.cancel?"INTERROTTO":(verified==EXIT_PARTIAL||g.missing)?"PARZIALE":"COMPLETO";
  if(!finalize_run(state,g.cancel?"INT":"PRE")) goto done; result=g.cancel?EXIT_CANCEL:same(state,"COMPLETO")?EXIT_OK:EXIT_PARTIAL;
  notify("Preparazione conclusa. Leggere RIPRISTINO.TXT; nessun driver installato.");
 }
 done:
 if(reportfile) CloseHandle(reportfile); if(instructions) CloseHandle(instructions); if(filesreport) CloseHandle(filesreport);
 release_devices(); g.devices=targets; g.last=targetlast; release_devices();
 mem_free(g.buffer); g.buffer=0; free_portable_manifest(m); g.os_minor=target_minor;
 return g.cancel?EXIT_CANCEL:g.fatal?EXIT_ERROR:result;
}
static int absolute_file(const char *input,char out[260]) {
 DWORD n; U32 i; char t[260]; if(!scopy(t,sizeof(t),input)) return 0; for(i=0;t[i];++i) if(t[i]=='/') t[i]='\\';
 if(slen(t)<4||!((t[1]==':'&&t[2]=='\\')||(t[0]=='\\'&&t[1]=='\\'))) return 0;
 n=GetFullPathNameA(t,260,out,0); if(!n||n>=260||!safe_relative(out+(out[1]==':'?3:2))) return 0; return 1;
}
static int validate_options_paths(void) {
 char p[260]; int i;
 if((opt.operation==OP_BACKUP||opt.operation==OP_LIST)&&*opt.offline) { if(!validate_input_dir(opt.offline,p)) return 0; scopy(opt.offline,sizeof(opt.offline),p); }
 if(*opt.input) { if(!validate_input_dir(opt.input,p)) return 0; scopy(opt.input,sizeof(opt.input),p); }
 if(*opt.other) { if(!validate_input_dir(opt.other,p)) return 0; scopy(opt.other,sizeof(opt.other),p); }
 for(i=0;opt.operation==OP_BACKUP&&i<opt.media_count;++i) { if(!validate_input_dir(opt.media[i],p)) return 0; scopy(opt.media[i],260,p); }
 if(*opt.out) {
  if(!normalize_destination(opt.out,p)||protected_path(p,opt.input)||protected_path(p,opt.other)||((opt.operation==OP_BACKUP||opt.operation==OP_LIST)&&protected_path(p,opt.offline))||protected_path(p,g.host_windows)) return 0;
  for(i=0;opt.operation==OP_BACKUP&&i<opt.media_count;++i) if(protected_path(p,opt.media[i])) return 0;
  scopy(opt.out,sizeof(opt.out),p); scopy(g.outbase,sizeof(g.outbase),p);
 }
 if((opt.operation==OP_BACKUP||opt.operation==OP_LIST)&&*opt.registry) { if(!absolute_file(opt.registry,p)||!is_file(p)) return 0; scopy(opt.registry,sizeof(opt.registry),p); }
 if((opt.operation==OP_BACKUP||opt.operation==OP_LIST)&&*opt.original) { if(!absolute_file(opt.original,p)) return 0; scopy(opt.original,sizeof(opt.original),p); }
 if(*opt.log) {
  if(!absolute_file(opt.log,p)||protected_path(p,g.windows)||protected_path(p,g.host_windows)||protected_path(p,opt.input)||protected_path(p,opt.other)||((opt.operation==OP_BACKUP||opt.operation==OP_LIST)&&protected_path(p,opt.offline))) return 0;
  for(i=0;opt.operation==OP_BACKUP&&i<opt.media_count;++i) if(protected_path(p,opt.media[i])) return 0;
  if(!make_parent(p)) return 0;
  g.external_log=CreateFileA(p,GENERIC_WRITE,FILE_SHARE_READ,0,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,0);
  if(g.external_log==INVALID_HANDLE_VALUE) { g.external_log=0; return 0; }
 }
 return 1;
}
static int source_registry(void) {
 char file[260],version[64]; HKEY key; int found=-1;
 if(!*opt.offline) return g.host_compatible;
 scopy(g.windows,sizeof(g.windows),opt.offline); if(!path_join(g.system,g.windows,"SYSTEM")) return 0;
 if(*opt.registry) scopy(file,sizeof(file),opt.registry); else if(!path_join(file,g.windows,"SYSTEM.DAT")) return 0;
 if(!offline_open(file)) return 0;
 if(reg_open(HKEY_LOCAL_MACHINE,"Software\\Microsoft\\Windows\\CurrentVersion",0,KEY_READ,&key)==ERROR_SUCCESS) {
  if(read_registry(key,"VersionNumber",version,sizeof(version))) { if(starts(version,"4.90")) found=90; else if(starts(version,"4.10")) found=10; else if(starts(version,"4.00")||starts(version,"4.0.")) found=0; } reg_close(key);
 }
 if(opt.offline_minor!=-1) { if(found!=-1&&found!=opt.offline_minor) { report("OFFLINE_OS_INCOERENTE",version); return 0; } found=opt.offline_minor; }
 if(found==-1) { report("OFFLINE_OS_NON_DETERMINATO","Specificare /offline-os 95, 98 o me dopo verifica della sorgente."); return 0; }
 g.os_minor=(U32)found; return 1;
}
int execute_operation(void) {
 int result=EXIT_ERROR;
 if(opt.operation==OP_HELP) { if(*opt.log) { if(!validate_options_paths()) return EXIT_USAGE; notify(cli_help()); } else if(opt.cli) MessageBoxA(g.window,cli_help(),"DrvSave9x - parametri",MB_OK|MB_ICONINFORMATION); result=EXIT_OK; goto done; }
 if(!validate_options_paths()) { notify("Percorsi non validi, log gia' esistente o destinazione interna alle sorgenti."); result=EXIT_USAGE; goto done; }
 notify("DrvSave9x " APP_VERSION " - operazione avviata.");
 g.include_orphans=opt.orphans;
 if(opt.operation==OP_BACKUP||opt.operation==OP_LIST) {
  if(!g.host_compatible&&!*opt.offline) { notify("Il backup/inventario live richiede Windows 95, 98 o Me."); result=EXIT_PLATFORM; goto done; }
  if(!source_registry()) { result=EXIT_ERROR; goto done; }
  if(opt.operation==OP_BACKUP) result=(int)backup_worker(0); else result=list_devices();
 } else if(opt.operation==OP_VERIFY) result=verify_backup(opt.input);
 else if(opt.operation==OP_COMPARE) result=compare_backups(opt.input,opt.other,opt.out);
 else if(opt.operation==OP_PREPARE) result=prepare_restore(opt.input,opt.out);
 done:
 if(!g.preview) offline_close();
 { char n[16],text[512]; number((U32)result,n); scopy(text,sizeof(text),"Codice di uscita: "); scat(text,sizeof(text),n); if(*g.result) { scat(text,sizeof(text)," - "); scat(text,sizeof(text),g.result); } notify(text); }
 if(g.external_log) { if(!close_report(g.external_log)) result=EXIT_ERROR; g.external_log=0; }
 if(g.fatal&&result!=EXIT_CANCEL) result=EXIT_ERROR; g.exit_code=result; return result;
}
