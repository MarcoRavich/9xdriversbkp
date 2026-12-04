#include "advanced.h"
Device *device_add(const char *driver,const char *fallback,int linked) {
 Device *d; HKEY h; char path[512]; LONG r;
 for(d=g.devices;d;d=d->next) if(same(d->key,driver)) { if(linked) d->linked=1; return d; }
 if(!safe_relative(driver)||slen(driver)>=sizeof(d->key)) { report("CHIAVE_DRIVER_NON_VALIDA",driver); return 0; }
 if(g.devicecount>=DEVICE_LIMIT) { report("LIMITE_DISPOSITIVI",driver); g.fatal=1; return 0; }
 d=mem_alloc(sizeof(*d)); if(!d) return 0;
 d->id=++g.devicecount; d->selected=1; d->linked=linked; scopy(d->key,sizeof(d->key),driver); scopy(d->description,sizeof(d->description),fallback);
 scopy(path,sizeof(path),CLASS_ROOT); scat(path,sizeof(path),"\\"); scat(path,sizeof(path),driver);
 r=reg_open(HKEY_LOCAL_MACHINE,path,0,KEY_READ,&h);
 if(r==ERROR_SUCCESS) {
  char desc[256];
  if(read_registry(h,"DriverDesc",desc,sizeof(desc))&&*desc) scopy(d->description,sizeof(d->description),desc);
  read_registry(h,"ProviderName",d->provider,sizeof(d->provider));
  read_registry(h,"InfPath",d->infname,sizeof(d->infname));
  read_registry(h,"InfSection",d->section,sizeof(d->section));
  read_registry(h,"DriverDate",d->date,sizeof(d->date));
  read_registry(h,"DriverVersion",d->version,sizeof(d->version));
  reg_close(h);
 } else report_error("CHIAVE_CLASSE",path,(DWORD)r);
 if(!*d->description) scopy(d->description,sizeof(d->description),driver);
 if(g.last) g.last->next=d; else g.devices=d; g.last=d;
 return d;
}
static void walk_enum(HKEY key,const char *path,int depth) {
 char driver[192],name[256],description[256],hardware[1024],subpath[768]; DWORD index; LONG r;
 if(g.cancel||g.fatal) return;
 if(depth>16) { report("LIMITE_REGISTRO",path); return; }
 if(read_registry(key,"Driver",driver,sizeof(driver))&&*driver) {
  Device *d;
  read_registry(key,"DeviceDesc",description,sizeof(description));
  read_registry(key,"HardwareID",hardware,sizeof(hardware));
  d=device_add(driver,description,1);
  attach_hardware(d,path,description,hardware);
 }
 for(index=0;!g.cancel&&!g.fatal;++index) {
  HKEY sub;
  r=reg_enum(key,index,name,sizeof(name));
  if(r==ERROR_NO_MORE_ITEMS) break;
  if(r!=ERROR_SUCCESS) { report_error("ENUM_REGISTRO",path,(DWORD)r); break; }
  if(!scopy(subpath,sizeof(subpath),path)||!scat(subpath,sizeof(subpath),"\\")||!scat(subpath,sizeof(subpath),name)) { report("REG_PERCORSO_LUNGO",name); continue; }
  r=reg_open(key,name,0,KEY_READ,&sub);
  if(r==ERROR_SUCCESS) { walk_enum(sub,subpath,depth+1); reg_close(sub); }
  else report_error("APERTURA_REGISTRO",subpath,(DWORD)r);
 }
}
void enumerate_devices(void) {
 HKEY root; LONG r; DWORD i;
 r=reg_open(HKEY_LOCAL_MACHINE,"Enum",0,KEY_READ,&root);
 if(r!=ERROR_SUCCESS) { report_error("ENUM_NON_DISPONIBILE","HKLM\\Enum",(DWORD)r); g.fatal=1; return; }
 walk_enum(root,"Enum",0); reg_close(root);
 if(!g.include_orphans||g.cancel||g.fatal) return;
 r=reg_open(HKEY_LOCAL_MACHINE,CLASS_ROOT,0,KEY_READ,&root);
 if(r!=ERROR_SUCCESS) { report_error("CLASSI_NON_DISPONIBILI",CLASS_ROOT,(DWORD)r); return; }
 for(i=0;!g.cancel&&!g.fatal;++i) {
  char cls[256]; HKEY hc; DWORD j;
  r=reg_enum(root,i,cls,sizeof(cls)); if(r==ERROR_NO_MORE_ITEMS) break;
  if(r!=ERROR_SUCCESS) { report_error("ENUM_CLASSI",CLASS_ROOT,(DWORD)r); break; }
  r=reg_open(root,cls,0,KEY_READ,&hc); if(r!=ERROR_SUCCESS) { report_error("CLASSE",cls,(DWORD)r); continue; }
  for(j=0;!g.cancel&&!g.fatal;++j) {
   char name[256],driver[512],inf[260]; HKEY hd;
   r=reg_enum(hc,j,name,sizeof(name)); if(r==ERROR_NO_MORE_ITEMS) break;
   if(r!=ERROR_SUCCESS) { report_error("ENUM_CLASSE",cls,(DWORD)r); break; }
   r=reg_open(hc,name,0,KEY_READ,&hd); if(r!=ERROR_SUCCESS) { report_error("VOCE_CLASSE",name,(DWORD)r); continue; }
   if(read_registry(hd,"InfPath",inf,sizeof(inf))&&*inf) {
    scopy(driver,sizeof(driver),cls); scat(driver,sizeof(driver),"\\"); scat(driver,sizeof(driver),name); device_add(driver,"",0);
   }
   reg_close(hd);
  }
  reg_close(hc);
 }
 reg_close(root);
}
