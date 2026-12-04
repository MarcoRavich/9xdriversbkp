#include "advanced.h"
static int token(const char **cursor,char *out,U32 cap) {
 const char *s=*cursor; U32 n=0; int quoted=0;
 while(*s==' '||*s=='\t') ++s; if(!*s) { *cursor=s; return 0; }
 while(*s&&(quoted||(*s!=' '&&*s!='\t'))) {
  U32 slashes=0; while(*s=='\\') { ++slashes; ++s; }
  if(*s=='"') {
   U32 i; for(i=0;i<slashes/2;++i) { if(n+1>=cap) return -1; out[n++]='\\'; }
   if(slashes&1) { if(n+1>=cap) return -1; out[n++]='"'; ++s; }
   else if(quoted&&s[1]=='"') { if(n+1>=cap) return -1; out[n++]='"'; s+=2; }
   else { quoted=!quoted; ++s; }
  } else {
   while(slashes--) { if(n+1>=cap) return -1; out[n++]='\\'; }
   if(!*s||(!quoted&&(*s==' '||*s=='\t'))) break;
   if((unsigned char)*s<32&&*s!='\t') return -1; if(n+1>=cap) return -1; out[n++]=*s++;
  }
 }
 if(quoted) return -1; out[n]=0; *cursor=s; return 1;
}
static int ids_ok(const char *s) { U32 n=0; int digits=0; if(!*s) return 0; for(;;++s) { if(*s>='0'&&*s<='9') { if(n>409||(!digits&&*s=='0')) return 0; n=n*10+(unsigned)(*s-'0'); if(n>DEVICE_LIMIT) return 0; ++digits; } else if(*s==','||!*s) { if(!digits) return 0; if(!*s) return 1; n=0; digits=0; } else return 0; } }
int parse_options(const char *command,Options *out,char *error,U32 cap) {
 const char *p=command; char arg[4096],value[4096]; int r,command_seen=0,count=0; U32 seen=0;
 memset(out,0,sizeof(*out)); out->orphans=1; out->offline_minor=-1;
 if(slen(command)>8191||token(&p,arg,sizeof(arg))!=1) goto bad;
 while((r=token(&p,arg,sizeof(arg)))!=0) {
  const char *key=arg; char *target=0; U32 targetcap=0,flag=0;
  if(r<0||++count>80) goto bad; out->cli=1;
  if(*key=='/') ++key; else if(*key=='-') { ++key; if(*key=='-') ++key; } else goto bad;
  if(same(key,"backup")||same(key,"list")||same(key,"verify")||same(key,"compare")||same(key,"prepare")||same(key,"help")||same(key,"?")) {
   if(command_seen++) goto bad; out->operation=same(key,"list")?OP_LIST:same(key,"verify")?OP_VERIFY:same(key,"compare")?OP_COMPARE:same(key,"prepare")?OP_PREPARE:(same(key,"help")||same(key,"?"))?OP_HELP:OP_BACKUP; continue;
  }
  if(same(key,"exclude-microsoft")) { out->exclude_microsoft=1; continue; }
  if(same(key,"allow-partial")) { out->allow_partial=1; continue; }
  if(same(key,"no-orphans")) { out->orphans=0; continue; }
#define OPTION(name,field,bit) if(same(key,name)) { target=out->field; targetcap=sizeof(out->field); flag=1U<<bit; }
  OPTION("out",out,0) else OPTION("input",input,1) else OPTION("other",other,2) else OPTION("log",log,3) else OPTION("offline",offline,4) else OPTION("registry",registry,5) else OPTION("original-windows",original,6) else OPTION("class",class_filter,7) else OPTION("provider",provider_filter,8) else OPTION("ids",ids,9)
#undef OPTION
  else if(same(key,"media")) { if(out->media_count>=MAX_MEDIA) goto bad; target=out->media[out->media_count++]; targetcap=260; }
  else if(!same(key,"offline-os")) goto bad;
  if(flag&&(seen&flag)) goto bad; seen|=flag;
  if(token(&p,value,sizeof(value))!=1||!*value) goto bad;
  if(same(key,"offline-os")) { if(out->offline_minor!=-1) goto bad; if(same(value,"95")) out->offline_minor=0; else if(same(value,"98")) out->offline_minor=10; else if(same(value,"me")) out->offline_minor=90; else goto bad; }
  else if(!scopy(target,targetcap,value)) goto bad;
 }
 if(!out->cli) return 1;
 if(!command_seen) goto bad; if(out->operation==OP_HELP) { error[0]=0; return 1; }
 if((out->operation==OP_BACKUP||out->operation==OP_LIST||out->operation==OP_COMPARE||out->operation==OP_PREPARE)&&!*out->out) goto bad;
 if((out->operation==OP_VERIFY||out->operation==OP_COMPARE||out->operation==OP_PREPARE)&&!*out->input) goto bad;
 if(out->operation==OP_COMPARE&&!*out->other) goto bad;
 if(out->operation!=OP_COMPARE&&*out->other) goto bad;
 if((out->operation==OP_BACKUP||out->operation==OP_LIST)&&*out->input) goto bad;
 if(out->operation==OP_VERIFY&&*out->out) goto bad;
 if((*out->registry||*out->original||out->offline_minor!=-1)&&!*out->offline) goto bad;
 if(*out->offline&&out->operation!=OP_BACKUP&&out->operation!=OP_LIST) goto bad;
 if(out->media_count&&out->operation!=OP_BACKUP) goto bad;
 if((out->operation==OP_COMPARE||out->operation==OP_VERIFY)&&(*out->ids||*out->class_filter||*out->provider_filter||out->exclude_microsoft)) goto bad;
 if(out->allow_partial&&out->operation!=OP_PREPARE) goto bad;
 if(*out->ids&&!ids_ok(out->ids)) goto bad;
 error[0]=0; return 1;
 bad: scopy(error,cap,"Parametri non validi, duplicati o incompleti. Usare DRVSAVE.EXE /help."); return 0;
}
const char *cli_help(void) {
 return "DrvSave9x " APP_VERSION "\r\n\r\n"
 "GUI: DRVSAVE.EXE (senza parametri).\r\n"
 "CLI (applicazione Windows, non DOS):\r\n"
 " /list /out CARTELLA [filtri]\r\n"
 " /backup /out CARTELLA [filtri] [/media CARTELLA] ...\r\n"
 " /verify /input BACKUP\r\n"
 " /compare /input VECCHIO /other NUOVO /out CARTELLA\r\n"
 " /prepare /input BACKUP /out CARTELLA [filtri] [/allow-partial]\r\n"
 "Filtri: /class TESTO /provider TESTO /exclude-microsoft /ids 1,3,7\r\n"
 "Inventario/backup: /no-orphans\r\n"
 "Offline: /offline WINDOWS [/registry SYSTEM.DAT] [/offline-os 95|98|me]\r\n"
 "         [/original-windows C:\\WINDOWS]\r\n"
 "Log esterno: /log FILE_NUOVO.TXT (non viene sovrascritto).\r\n"
 "Usare virgolette per percorsi con spazi. Max 8 cartelle /media.\r\n\r\n"
 "Codici: 0 riuscito; 1 confronto con differenze; 2 parziale/da verificare;\r\n"
 "3 errore/integrita' fallita; 4 annullato; 5 parametri; 6 sistema non supportato.\r\n"
 "Da COMMAND.COM usare START /WAIT per attendere un'applicazione Windows.\r\n"
 "Non c'e' output su console: leggere il /log o i rapporti nella cartella.\r\n\r\n"
 "PREPARE prepara file e istruzioni; NON installa o modifica il registro.\r\n"
 "CAB integrati: nessuna compressione e MSZIP, volumi singoli.\r\n"
 "LZX, Quantum, CAB multivolume, SZDD/KWAJ e VMM32 non sono estratti.\r\n"
 "CREG 1.0: lettura offline sperimentale; non importa hive NT.\r\n"
 "Fornitore Microsoft = testo dichiarato, non verifica della firma.\r\n"
 "Compatibilita' Win95/98/Me progettata, non collaudata su OS reale.\r\n";
}
