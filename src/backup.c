#include "advanced.h"
typedef struct Doc { Inf *inf; char path[260]; int included; } Doc;
typedef struct Job { struct Job *next; Doc *doc; int kind; char section[256]; } Job;
typedef struct Package { Doc *docs[DOC_LIMIT]; int ndocs,njobs; Job *first,*last; char root[260],pkg[260]; U32 request_number; } Package;
static Doc *add_doc(Package *,const char *,const char *,int);
static void save_request(Package *,Doc *,const char *,const char *,const char *);
static int number_id(const char *s,int *out) { int n=0,sign=1; if(*s=='-') { sign=-1; ++s; } if(!*s) return 0; while(*s) { if(*s<'0'||*s>'9'||n>1000000) return 0; n=n*10+(*s++-'0'); } *out=sign*n; return 1; }
static int setup_directory(const char *value,const char *subkey,char out[260]) { HKEY h; LONG r=reg_open(HKEY_LOCAL_MACHINE,subkey,0,KEY_READ,&h); int ok; if(r!=ERROR_SUCCESS) return 0; ok=read_registry(h,value,out,260); reg_close(h); if(ok&&*out&&g.offline) { char mapped[260]; if(!remap_offline(out,mapped)) return 0; return scopy(out,260,mapped); } return ok&&*out; }
static int map_dir(int id,char out[260]) {
 const char *reg=0; const char *setup="Software\\Microsoft\\Windows\\CurrentVersion\\Setup";
 switch(id) {
  case 10: return scopy(out,260,g.windows);
  case 11: return scopy(out,260,g.system);
  case 12: return path_join(out,g.system,"IOSUBSYS");
  case 13: return path_join(out,g.windows,"COMMAND");
  case 17: return path_join(out,g.windows,"INF");
  case 18: return path_join(out,g.windows,"HELP");
  case 20: return path_join(out,g.windows,"FONTS");
  case 21: return path_join(out,g.system,"VIEWERS");
  case 22: return path_join(out,g.system,"VMM32");
  case 23: if(setup_directory("ICMPath",setup,out)) return 1; return path_join(out,g.system,"COLOR");
  case 1: reg="SourcePath"; break;
  case 19: reg="WinAdminDir"; break;
  case 24: reg="AppsDir"; break;
  case 25: reg="SharedDir"; break;
  case 26: reg="WinBootDir"; break;
  case 27: reg="MachineDir"; break;
  case 28: reg="HostWinBootDir"; break;
  case 30: reg="BootDir"; break;
  case 31: reg="BootHost"; break;
 }
 if(reg) return setup_directory(reg,setup,out);
 if(id>0) { char n[16]; number((U32)id,n); return setup_directory(n,"Software\\Microsoft\\Windows\\CurrentVersion\\Setup\\VarLDID",out); }
 out[0]=0; return 0;
}
static int installed_dir(Doc *doc,const char *section,char out[260]) {
 const char *v=inf_value(doc->inf,"DestinationDirs",section); char idstr[64],sub[260],expanded[260],base[260]; int id;
 if(!v) v=inf_value(doc->inf,"DestinationDirs","DefaultDestDir");
 if(!v||csv_field(v,0,idstr,sizeof(idstr))!=1||!number_id(idstr,&id)) return 0;
 sub[0]=0; if(csv_field(v,1,sub,sizeof(sub))<0) return 0;
 if(*sub) { if(!inf_expand(doc->inf,sub,expanded,sizeof(expanded))) return 0; } else expanded[0]=0;
 if(id==-1||id==65535) return remap_offline(expanded,out)&&slen(out)>3&&out[1]==':'&&out[2]=='\\';
 if(!map_dir(id,base)) return 0;
 if(!*expanded) return scopy(out,260,base);
 if(!safe_relative(expanded)) return 0;
 return path_join(out,base,expanded);
}
static int lookup_inf(const char *name,const char *relative_to,char out[260]) {
 char directory[260],candidate[260]; FileNode *f,*only=0; int n=0;
 if(slen(name)>=260||!*name) return 0;
 if(slen(name)>2&&name[1]==':'&&name[2]=='\\') { if(remap_offline(name,out)&&is_file(out)) return 1; return 0; }
 if(!safe_relative(name)) return 0;
 if(relative_to&&*relative_to) { char *b; scopy(directory,sizeof(directory),relative_to); b=(char *)base_name(directory); if(b>directory) b[-1]=0; if(path_join(candidate,directory,name)&&is_file(candidate)) return scopy(out,260,candidate); }
 if(path_join(directory,g.windows,"INF")&&path_join(candidate,directory,name)&&is_file(candidate)) return scopy(out,260,candidate);
 if(path_join(directory,g.windows,"INF\\OTHER")&&path_join(candidate,directory,name)&&is_file(candidate)) return scopy(out,260,candidate);
 for(f=find_files(name);f;f=f->hashnext) if(same(f->base,base_name(name))) { only=f; ++n; }
 if(n==1) { report("INF_RICERCA_PER_NOME",only->path); return scopy(out,260,only->path); }
 if(n>1) report("INF_AMBIGUO",name);
 if(!n&&media_recover(name,base_name(name),out)==1) return 1;
 return 0;
}
static int source_layout(Package *p,Doc *doc,const char *name,char out[260]) {
 const char *v=inf_value(doc->inf,"SourceDisksFiles",name),*disk=0; Doc *owner=doc; char id[64],filedir[260],diskdir[260],raw[260],expanded[260]; int i;
 /* The undecorated sections are the Win9x distribution layout, not NT-specific sections. */
 if(!v) for(i=0;i<p->ndocs;++i) { if(p->docs[i]==doc) continue; v=inf_value(p->docs[i]->inf,"SourceDisksFiles",name); if(v) { owner=p->docs[i]; break; } }
 if(!v) { report("LAYOUT_ASSENTE",name); return scopy(out,260,name); }
 if(csv_field(v,0,id,sizeof(id))!=1) return 0;
 filedir[0]=0; if(csv_field(v,1,filedir,sizeof(filedir))<0) return 0;
 disk=inf_value(owner->inf,"SourceDisksNames",id);
 if(!disk) disk=inf_value(doc->inf,"SourceDisksNames",id);
 diskdir[0]=0;
 if(disk) { if(csv_field(disk,3,diskdir,sizeof(diskdir))<0) return 0; }
 else report("DISCO_SORGENTE_ASSENTE",name);
 raw[0]=0;
 { const char *s=diskdir; while(*s=='\\'||*s=='/') ++s; if(!scopy(raw,sizeof(raw),s)) return 0; }
 { U32 n=slen(raw); while(n&&(raw[n-1]=='\\'||raw[n-1]=='/')) raw[--n]=0; }
 if(*filedir) { const char *s=filedir; while(*s=='\\'||*s=='/') ++s; if(*raw&&!scat(raw,sizeof(raw),"\\")) return 0; if(!scat(raw,sizeof(raw),s)) return 0; }
 { U32 n=slen(raw); while(n&&(raw[n-1]=='\\'||raw[n-1]=='/')) raw[--n]=0; }
 if(*raw) {
  if(!inf_expand(owner->inf,raw,expanded,sizeof(expanded))||!safe_relative(expanded)) return 0;
  if(!path_join(out,expanded,name)) return 0;
 } else if(!scopy(out,260,name)) return 0;
 return safe_relative(out);
}
static int copy_record(Doc *doc,const char *section,const char *want,const char *source,const char *dest,const char *status) {
 U32 size,crc; int result=copy_verified(source,dest,&size,&crc);
 manifest(doc?doc->path:"",section,want,source,dest,result?status:"COPIA_FALLITA",size,crc);
 if(!result) ++g.missing;
 return result;
}
static void ambiguous_candidates(Package *p,Doc *doc,const char *section,const char *installed,const char *searchname) {
 FileNode *f; U32 i=0; char req[16],num[16],rel[260],dest[260];
 ++g.ambiguous; report("FILE_AMBIGUO",installed); number(p->request_number,req);
 for(f=find_files(searchname);f&&!g.cancel&&!g.fatal;f=f->hashnext) if(same(f->base,base_name(searchname))) {
  ++i; number(i,num); scopy(rel,sizeof(rel),"AMBIG\\R"); scat(rel,sizeof(rel),req); scat(rel,sizeof(rel),"\\C"); scat(rel,sizeof(rel),num); scat(rel,sizeof(rel),"\\");
  if(!scat(rel,sizeof(rel),f->base)||!path_join(dest,p->root,rel)) { report("PERCORSO_LUNGO",f->path); continue; }
  copy_record(doc,section,installed,f->path,dest,"CANDIDATO_NON_SELEZIONATO");
 }
}
static void save_request(Package *p,Doc *doc,const char *section,const char *installed,const char *original) {
 char diskrel[260],dest[260],installdir[260],actual[260]; const char *status="COPIATO_ESATTO",*name=installed; FileNode *f,*only=0; int count=0;
 if(g.cancel||g.fatal) return;
 ++g.requests; ++p->request_number;
 if(!safe_relative(installed)||!safe_relative(original)||base_name(installed)!=installed||base_name(original)!=original) {
  ++g.missing; report("NOME_FILE_NON_SUPPORTATO",installed); manifest(doc->path,section,installed,"","","NOME_NON_VALIDO",0,0); return;
 }
 if(!source_layout(p,doc,original,diskrel)||!path_join(dest,p->pkg,diskrel)) { ++g.missing; report("LAYOUT_NON_VALIDO",original); manifest(doc->path,section,installed,"","","LAYOUT_NON_VALIDO",0,0); return; }
 actual[0]=0;
 if(installed_dir(doc,section,installdir)&&path_join(actual,installdir,installed)&&is_file(actual)) {
  if(actual[0]=='\\') { ++g.missing; report("SORGENTE_RETE_NON_LETTA",actual); return; }
  copy_record(doc,section,installed,actual,dest,status); return;
 }
 for(f=find_files(name);f;f=f->hashnext) if(same(f->base,name)) { only=f; ++count; }
 if(!count&&!same(original,installed)) {
  name=original;
  for(f=find_files(name);f;f=f->hashnext) if(same(f->base,name)) { only=f; ++count; }
 }
 if(count==1) { report("RICERCA_PER_NOME_VERIFICARE",only->path); copy_record(doc,section,installed,only->path,dest,"COPIATO_PER_NOME_VERIFICARE"); }
 else if(count>1) ambiguous_candidates(p,doc,section,installed,name);
 else { int r=media_recover(diskrel,original,actual); if(r==1) { report("SUPPORTO_ORIGINALE_VERIFICARE_VERSIONE",actual); copy_record(doc,section,installed,actual,dest,"RECUPERATO_DA_SUPPORTO_VERIFICARE"); } else { ++g.missing; report("FILE_MANCANTE",installed); manifest(doc->path,section,installed,"",dest,r<0?"SUPPORTO_AMBIGUO_O_NON_LEGGIBILE":"MANCANTE",0,0); } }
}
static void add_job(Package *p,Doc *doc,const char *name,int kind) {
 Job *j;
 if(!*name||slen(name)>255) { report("SEZIONE_NON_VALIDA",name); ++g.missing; return; }
 for(j=p->first;j;j=j->next) if(j->doc==doc&&j->kind==kind&&same(j->section,name)) return;
 if(!inf_section(doc->inf,name)) { report("SEZIONE_MANCANTE",name); ++g.missing; return; }
 if(p->njobs>=JOB_LIMIT) { report("LIMITE_SEZIONI",doc->path); g.fatal=1; return; }
 j=mem_alloc(sizeof(*j)); if(!j) return; j->doc=doc; j->kind=kind; scopy(j->section,sizeof(j->section),name);
 if(p->last) p->last->next=j; else p->first=j; p->last=j; ++p->njobs;
}
static Doc *add_doc(Package *p,const char *name,const char *relative,int included) {
 char path[260],dest[260],field[260]; Doc *doc; const char *layout,*cat; int i;
 if(!lookup_inf(name,relative,path)) { report("INF_MANCANTE",name); ++g.missing; manifest(name,"","","","","INF_MANCANTE",0,0); return 0; }
 for(i=0;i<p->ndocs;++i) if(same(p->docs[i]->path,path)) { if(included) p->docs[i]->included=1; return p->docs[i]; }
 if(p->ndocs>=DOC_LIMIT) { report("LIMITE_INF",path); ++g.missing; return 0; }
 doc=mem_alloc(sizeof(*doc)); if(!doc) return 0;
 scopy(doc->path,sizeof(doc->path),path); doc->included=included;
 /* Preserve even INF files the parser cannot interpret. */
 if(path_join(dest,p->pkg,base_name(path))) copy_record(doc,"INF",base_name(path),path,dest,"INF_ORIGINALE");
 else { report("PERCORSO_LUNGO",path); ++g.missing; }
 doc->inf=load_inf(path); if(!doc->inf) { ++g.missing; mem_free(doc); return 0; }
 p->docs[p->ndocs++]=doc;
 layout=inf_value(doc->inf,"Version","LayoutFile");
 if(layout) for(i=0;!g.cancel&&!g.fatal;++i) { int r=csv_field(layout,i,field,sizeof(field)); if(r==0) break; if(r<0) { report("LAYOUT_SINTASSI",path); ++g.missing; break; } if(*field) add_doc(p,field,path,0); }
 cat=inf_value(doc->inf,"Version","CatalogFile");
 if(cat&&csv_field(cat,0,field,sizeof(field))==1&&*field&&safe_relative(field)&&base_name(field)==field) {
  char source[260];
  if(lookup_inf(field,path,source)&&path_join(dest,p->pkg,field)) copy_record(doc,"CATALOGO",field,source,dest,"CATALOGO");
  else { report("CATALOGO_MANCANTE",field); ++g.missing; manifest(path,"CATALOGO",field,"","","MANCANTE",0,0); }
 }
 return doc;
}
static void process_job(Package *p,Job *job) {
 InfSection *section=inf_section(job->doc->inf,job->section); InfLine *line; char field[512],expanded[512],source[260],installed[260];
 if(!section) return;
 if(job->kind==1) {
  for(line=section->first;line&&!g.cancel&&!g.fatal;line=line->next) {
   const char *v=line->value;
   if(*line->key) { report("COPYLIST_SINTASSI",line->key); ++g.missing; continue; }
   if(csv_field(v,0,installed,sizeof(installed))!=1||!*installed) { report("COPYLIST_SINTASSI",v); ++g.missing; continue; }
   source[0]=0; if(csv_field(v,1,source,sizeof(source))<0) { report("COPYLIST_SINTASSI",v); ++g.missing; continue; }
   if(!*source) scopy(source,sizeof(source),installed);
   save_request(p,job->doc,job->section,installed,source);
  }
  return;
 }
 /* Load Include documents before resolving Needs, regardless of textual order. */
 for(line=section->first;line&&!g.cancel&&!g.fatal;line=line->next) if(same(line->key,"Include")) {
  int i; for(i=0;;++i) { int r=csv_field(line->value,i,field,sizeof(field)); if(r==0) break; if(r<0) { report("INCLUDE_SINTASSI",line->value); ++g.missing; break; } if(!inf_expand(job->doc->inf,field,expanded,sizeof(expanded))) { report("STRINGA_NON_RISOLTA",field); ++g.missing; continue; } add_doc(p,expanded,job->doc->path,1); }
 }
 for(line=section->first;line&&!g.cancel&&!g.fatal;line=line->next) {
  if(same(line->key,"CopyFiles")) {
   int i; for(i=0;;++i) {
    int r=csv_field(line->value,i,field,sizeof(field)); if(r==0) break; if(r<0) { report("COPYFILES_SINTASSI",line->value); ++g.missing; break; }
    if(!inf_expand(job->doc->inf,field,expanded,sizeof(expanded))) { report("STRINGA_NON_RISOLTA",field); ++g.missing; continue; }
    if(expanded[0]=='@') save_request(p,job->doc,"DefaultDestDir",expanded+1,expanded+1);
    else if(*expanded) add_job(p,job->doc,expanded,1);
   }
  } else if(same(line->key,"Needs")) {
   int i; for(i=0;;++i) {
    int r=csv_field(line->value,i,field,sizeof(field)),j,found=0; if(r==0) break; if(r<0) { report("NEEDS_SINTASSI",line->value); ++g.missing; break; }
    if(!inf_expand(job->doc->inf,field,expanded,sizeof(expanded))) { report("STRINGA_NON_RISOLTA",field); ++g.missing; continue; }
    if(inf_section(job->doc->inf,expanded)) { add_job(p,job->doc,expanded,0); found=1; }
    else for(j=0;j<p->ndocs;++j) if(p->docs[j]->included&&inf_section(p->docs[j]->inf,expanded)) { add_job(p,p->docs[j],expanded,0); ++found; }
    if(!found) { report("NEEDS_NON_RISOLTO",expanded); ++g.missing; }
    if(found>1) report("NEEDS_MULTIPLO_VERIFICARE",expanded);
   }
  } else if(same(line->key,"CopyINF")) {
   int i; for(i=0;;++i) { int r=csv_field(line->value,i,field,sizeof(field)); if(r==0) break; if(r<0||!inf_expand(job->doc->inf,field,expanded,sizeof(expanded))) { report("COPYINF_NON_VALIDO",line->value); ++g.missing; break; } add_doc(p,expanded,job->doc->path,0); }
  } else if(same(line->key,"RenFiles")||same(line->key,"RegisterDlls")||same(line->key,"RunPreSetupCommands")||same(line->key,"RunPostSetupCommands")) {
   report("DIRETTIVA_NON_INTERPRETATA",line->key);
  }
 }
}
static int nt_section(const char *s) { return contains(s,".NT")||contains(s,".AMD64")||contains(s,".IA64")||contains(s,".ARM"); }
void backup_device(Device *device) {
 Package *p; Doc *doc=0; Job *job; char num[16],name[32],msg[600],status[64]; U32 before_missing=g.missing,before_amb=g.ambiguous,before_warn=g.warnings,before_req=g.requests; const char *row[11]; int i;
 g.current_device=(int)device->id;
 number(device->id,num); scopy(name,sizeof(name),"D"); scat(name,sizeof(name),num);
 scopy(msg,sizeof(msg),"Salvataggio "); scat(msg,sizeof(msg),num); scat(msg,sizeof(msg),": "); scat(msg,sizeof(msg),device->description); notify(msg);
 p=mem_alloc(sizeof(*p)); if(!p) return;
 if(!path_join(p->root,g.run,name)||!path_join(p->pkg,p->root,"PACKAGE")||!make_dirs(p->pkg)) { ++g.missing; goto finish; }
 if(!*device->infname) { report("INF_NON_REGISTRATO",device->key); ++g.missing; goto finish; }
 doc=add_doc(p,device->infname,0,1); if(!doc) goto finish;
 if(*device->section&&inf_section(doc->inf,device->section)) {
  char aux[512];
  add_job(p,doc,device->section,0);
  scopy(aux,sizeof(aux),device->section); scat(aux,sizeof(aux),".HW"); if(inf_section(doc->inf,aux)) add_job(p,doc,aux,0);
  if(inf_section(doc->inf,"ClassInstall")) add_job(p,doc,"ClassInstall",0);
  if(inf_section(doc->inf,"ClassInstall32")) add_job(p,doc,"ClassInstall32",0);
 } else {
  InfSection *s; report("SEZIONE_NON_REGISTRATA_O_ASSENTE","Ricerca conservativa in tutte le sezioni CopyFiles non NT; verificare i risultati.");
  for(s=doc->inf->first;s;s=s->next) if(!nt_section(s->name)) { InfLine *l; for(l=s->first;l;l=l->next) if(same(l->key,"CopyFiles")) { add_job(p,doc,s->name,0); break; } }
 }
 for(job=p->first;job&&!g.cancel&&!g.fatal;job=job->next) process_job(p,job);
 finish:
 if(g.cancel) scopy(status,sizeof(status),"INTERROTTO");
 else if(g.fatal) scopy(status,sizeof(status),"ERRORE");
 else if(g.missing>before_missing||g.ambiguous>before_amb) scopy(status,sizeof(status),"PARZIALE");
 else if(g.warnings>before_warn) scopy(status,sizeof(status),"DA_VERIFICARE");
 else if(g.requests==before_req) scopy(status,sizeof(status),"SOLO_INF");
 else scopy(status,sizeof(status),"COPIATO_NON_COLLAUDATO");
 row[0]=num; row[1]=device->key; row[2]=device->description; row[3]=device->provider; row[4]=device->date; row[5]=device->version; row[6]=device->infname; row[7]=device->section; row[8]=device->linked?"ASSOCIATO_A_ENUM":"VOCE_DI_CLASSE"; row[9]=status; row[10]=name; csv_row(g.drivers,row,11); portable_package(device,status);
 for(job=p->first;job;) { Job *next=job->next; mem_free(job); job=next; }
 for(i=0;i<p->ndocs;++i) { inf_free(p->docs[i]->inf); mem_free(p->docs[i]); }
 mem_free(p); ++g.device_done;
}
