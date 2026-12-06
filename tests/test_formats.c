#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mock_win32.h"
static unsigned tests,deflate_cases;
#define CHECK(x) do { ++tests; if(!(x)) { fprintf(stderr,"FAIL formats line %d: %s\n",__LINE__,#x); exit(1); } }while(0)
static void reset(void) { finish_resources(); memset(&g,0,sizeof(g)); memset(&opt,0,sizeof(opt)); opt.orphans=1; opt.offline_minor=-1; g_heap=GetProcessHeap(); strcpy(g.windows,"C:\\WINDOWS"); strcpy(g.system,"C:\\WINDOWS\\SYSTEM"); strcpy(g.host_windows,g.windows); strcpy(g.host_system,g.system); g.os_minor=10; g.host_compatible=1; }
static unsigned char *fixture(const char *name,U32 *size) {
 char path[512]; FILE *f; long length; unsigned char *data;
 snprintf(path,sizeof(path),"build/fixtures/%s",name); f=fopen(path,"rb"); CHECK(f!=0); CHECK(!fseek(f,0,SEEK_END)); length=ftell(f); CHECK(length>=0&&length<100000000); rewind(f); data=malloc((size_t)length+1); CHECK(data!=0); CHECK(fread(data,1,(size_t)length,f)==(size_t)length); fclose(f); *size=(U32)length; data[length]=0; return data;
}
static void install_fixture(const char *name,const char *path) { U32 n; unsigned char *p=fixture(name,&n); mock_putn(path,p,n); free(p); }
static U32 get32(const unsigned char *p) { return p[0]|((U32)p[1]<<8)|((U32)p[2]<<16)|((U32)p[3]<<24); }
static U32 random_state=0x9a52dc65U;
static U32 next_random(void) { random_state^=random_state<<13; random_state^=random_state>>17; random_state^=random_state<<5; return random_state; }
static void deflate_tests(void) {
 unsigned char *data,*output=malloc(32768),*window=malloc(32768),fuzz[512]; U32 size,pos=0,i;
 CHECK(output&&window); data=fixture("deflate-corpus.bin",&size);
 while(pos<size) {
  U32 dict,n,packed,total; CHECK(size-pos>=12); dict=get32(data+pos); n=get32(data+pos+4); packed=get32(data+pos+8); pos+=12; CHECK(dict<=32768&&n<=32768&&dict+n+packed<=size-pos);
  memset(window,0,32768); memcpy(window,data+pos,dict); total=dict; CHECK(inflate_raw(data+pos+dict+n,packed,window,&total,output,n)); CHECK(total==dict+n); CHECK(!memcmp(output,data+pos+dict,n));
  /* Truncation must not be accepted as the complete stream. */
  memcpy(window,data+pos,dict); total=dict; CHECK(!inflate_raw(data+pos+dict+n,packed-1,window,&total,output,n));
  ++deflate_cases; pos+=dict+n+packed;
 }
 CHECK(deflate_cases==150); free(data);
 for(i=0;i<10000;++i) {
  U32 j,n=next_random()%sizeof(fuzz),expected=next_random()%32769,total=0; for(j=0;j<n;++j) fuzz[j]=(unsigned char)next_random(); memset(window,0,32768);
  { int r=inflate_raw(fuzz,n,window,&total,output,expected); CHECK(r==0||r==1); CHECK(total<=expected); }
 }
 free(window); free(output);
}
static void cab_tests(void) {
 const char *names[]={"stored","mszip","fixed","reserved"}; const char *bad[]={"checksum-bad","truncated","lzx","multi","duplicate"};
 unsigned i; unsigned char *expected; U32 size; char path[260],dest[260],sha[65],want[65]; SHA256 h;
 expected=fixture("payload.bin",&size); sha_init(&h); sha_update(&h,expected,size); sha_finish(&h,want); free(expected);
 for(i=0;i<4;++i) {
  char fname[64]; U32 n; snprintf(fname,sizeof(fname),"%s.cab",names[i]); snprintf(path,sizeof(path),"C:\\MEDIA\\%s",fname); install_fixture(fname,path); snprintf(dest,sizeof(dest),"C:\\EXTRACT\\%s.vxd",names[i]);
  CHECK(cab_extract_file(path,"media\\bin\\payload.vxd",dest)); CHECK(sha_file(dest,&n,sha)&&n==size&&!strcmp(sha,want)); CHECK(!cab_extract_file(path,"media\\bin\\payload.vxd",dest)); CHECK(sha_file(dest,&n,sha)&&!strcmp(sha,want));
  snprintf(dest,sizeof(dest),"C:\\EXTRACT\\empty-%s.sys",names[i]); CHECK(cab_extract_file(path,"empty.sys",dest)); CHECK(sha_file(dest,&n,sha)&&n==0);
 }
 for(i=0;i<5;++i) { char fname[64]; snprintf(fname,sizeof(fname),"%s.cab",bad[i]); snprintf(path,sizeof(path),"C:\\MEDIA\\%s",fname); install_fixture(fname,path); snprintf(dest,sizeof(dest),"C:\\EXTRACT\\bad-%u.vxd",i); CHECK(!cab_extract_file(path,i==4?"payload.vxd":"media\\bin\\payload.vxd",dest)); CHECK(!is_file(dest)); }
 mock_fail_write_to("failure.vxd"); CHECK(!cab_extract_file("C:\\MEDIA\\mszip.cab","media\\bin\\payload.vxd","C:\\EXTRACT\\failure.vxd")); CHECK(!is_file("C:\\EXTRACT\\failure.vxd")); mock_fail_write_to("");
 g.cancel=1; CHECK(!cab_extract_file("C:\\MEDIA\\mszip.cab","media\\bin\\payload.vxd","C:\\EXTRACT\\cancel.vxd")); CHECK(!is_file("C:\\EXTRACT\\cancel.vxd")); g.cancel=0;
 /* Folder/CD and CAB candidates with distinct content must remain ambiguous. */
 reset(); strcpy(g.run,"C:\\RECOVERY\\WRK0001"); strcpy(g.outbase,"C:\\RECOVERY");
 install_fixture("recover.cab","E:\\CD\\drivers.cab"); strcpy(opt.media[0],"E:\\CD"); opt.media_count=1; media_index(); CHECK(media_recover("media\\payload.vxd","payload.vxd",dest)==1); { char *s=mock_read(dest); CHECK(s&&!strcmp(s,"RECOVERED PAYLOAD")); free(s); }
 media_close(); install_fixture("recover-other.cab","E:\\CD\\different.cab"); media_index(); CHECK(media_recover("media\\payload.vxd","payload.vxd",dest)==-1); CHECK(g.ambiguous>0); media_close(); CHECK(DeleteFileA("E:\\CD\\different.cab"));
 mock_put("E:\\CD\\media\\payload.vxd","RECOVERED PAYLOAD"); media_index(); CHECK(media_recover("media\\payload.vxd","payload.vxd",dest)==1); media_close();
 install_fixture("unsafe.cab","E:\\UNSAFE\\bad.cab"); opt.media_count=1; strcpy(opt.media[0],"E:\\UNSAFE"); media_index(); CHECK(media_recover("escape.vxd","escape.vxd",dest)==0); CHECK(g.warnings>0); finish_resources();
 /* Full backup can use supplied media when the installed file is absent. */
 reset(); mock_clear_registry(); mock_put("C:\\WINDOWS\\INF\\recover.inf","[Version]\nSignature=\"$CHICAGO$\"\n[Install]\nCopyFiles=@payload.vxd\n[DestinationDirs]\nDefaultDestDir=11\n[SourceDisksFiles]\npayload.vxd=1\n[SourceDisksNames]\n1=\"Disk\",,,\\media\n");
 mock_value("Enum\\PCI\\DEV\\0000","Driver","Media\\0000"); mock_value(CLASS_ROOT "\\Media\\0000","InfPath","recover.inf"); mock_value(CLASS_ROOT "\\Media\\0000","InfSection","Install");
 opt.operation=OP_BACKUP; strcpy(opt.out,"C:\\RECOVEREDBACKUP"); strcpy(opt.media[0],"E:\\CD"); opt.media_count=1;
 CHECK(execute_operation()==EXIT_PARTIAL); CHECK(!g.missing&&!g.fatal); CHECK(is_file("C:\\RECOVEREDBACKUP\\PAR0001\\D1\\PACKAGE\\media\\payload.vxd")); CHECK(verify_backup(g.result)==EXIT_PARTIAL);
}
static void creg_tests(void) {
 const char *bad[]={"nt-hive.dat","cycle.dat","out-of-bounds.dat","truncated.dat"}; unsigned i; HKEY key; char text[1024],mapped[260];
 reset(); install_fixture("system.dat","D:\\OFFLINE\\WINDOWS\\SYSTEM.DAT"); strcpy(g.windows,"D:\\OFFLINE\\WINDOWS"); strcpy(g.system,"D:\\OFFLINE\\WINDOWS\\SYSTEM");
 CHECK(offline_open("D:\\OFFLINE\\WINDOWS\\SYSTEM.DAT")); CHECK(g.offline); CHECK(!strcmp(g.original_windows,"C:\\WINDOWS"));
 CHECK(reg_open(HKEY_LOCAL_MACHINE,"Software\\Microsoft\\Windows\\CurrentVersion",0,KEY_READ,&key)==ERROR_SUCCESS); CHECK(read_registry(key,"VersionNumber",text,sizeof(text))&&!strcmp(text,"4.10.2222")); CHECK(reg_close(key)==0);
 CHECK(remap_offline("C:\\WINDOWS\\INF\\offline.inf",mapped)&&!strcmp(mapped,"D:\\OFFLINE\\WINDOWS\\INF\\offline.inf")); CHECK(!remap_offline("C:\\OTHER\\driver.sys",mapped)); CHECK(!remap_offline("C:\\WINDOWS\\..\\outside",mapped));
 g.include_orphans=1; enumerate_devices(); enrich_devices(); apply_filters(); CHECK(!g.fatal&&g.devicecount==1&&g.devices); CHECK(!strcmp(g.devices->key,"MEDIA\\0000")); CHECK(!strcmp(g.devices->hardware,"PCI\\SYNTHETIC|PCI\\ALT")); CHECK(!strcmp(g.devices->version,"1.2.3")); release_devices(); offline_close(); CHECK(!g.offline);
 for(i=0;i<4;++i) { install_fixture(bad[i],"D:\\bad.dat"); CHECK(!offline_open("D:\\bad.dat")); CHECK(!g.offline); }
 /* Live backup must not accidentally read the host's similarly named file. */
 mock_put("D:\\OFFLINE\\WINDOWS\\INF\\offline.inf","[Version]\nSignature=\"$CHICAGO$\"\n[Install]\nCopyFiles=@offline.vxd\n[DestinationDirs]\nDefaultDestDir=11\n[SourceDisksFiles]\noffline.vxd=1\n[SourceDisksNames]\n1=\"Disk\"\n");
 mock_put("D:\\OFFLINE\\WINDOWS\\SYSTEM\\offline.vxd","OFFLINE CORRECT"); mock_put("C:\\WINDOWS\\SYSTEM\\offline.vxd","HOST MUST NOT BE READ");
 reset(); opt.operation=OP_BACKUP; strcpy(opt.offline,"D:\\OFFLINE\\WINDOWS"); strcpy(opt.out,"D:\\OFFLINEBACKUPS"); CHECK(execute_operation()==EXIT_OK); CHECK(!g.offline); CHECK(!strcmp(g.result,"D:\\OFFLINEBACKUPS\\BAK0001")); CHECK(verify_backup(g.result)==EXIT_OK);
 { char *s=mock_read("D:\\OFFLINEBACKUPS\\BAK0001\\D1\\PACKAGE\\offline.vxd"); CHECK(s&&!strcmp(s,"OFFLINE CORRECT")); free(s); }
 reset(); opt.operation=OP_BACKUP; strcpy(opt.offline,"D:\\OFFLINE\\WINDOWS"); strcpy(opt.out,"D:\\OFFLINEBACKUPS"); opt.offline_minor=0; CHECK(execute_operation()==EXIT_ERROR); CHECK(!is_file("D:\\OFFLINEBACKUPS\\BAK0002\\MANIFEST.DSV"));
 reset(); g.host_compatible=0; opt.operation=OP_LIST; strcpy(opt.offline,"D:\\OFFLINE\\WINDOWS"); strcpy(opt.out,"D:\\OFFLINEBACKUPS"); CHECK(execute_operation()==EXIT_OK); CHECK(is_file("D:\\OFFLINEBACKUPS\\LST0002\\DRIVERS.CSV")); CHECK(!is_file("D:\\OFFLINEBACKUPS\\LST0002\\MANIFEST.DSV"));
 reset(); opt.operation=OP_BACKUP; opt.snapshot=SNAPSHOT_WITH_INI;
 strcpy(opt.offline,"D:\\OFFLINE\\WINDOWS"); strcpy(opt.out,"D:\\ARCHIVE");
 mock_put("C:\\WINDOWS\\SYSTEM\\VMM32.VXD","HOST");
 mock_put("D:\\OFFLINE\\WINDOWS\\SYSTEM\\VMM32.VXD","OFFLINE");
 mock_put("D:\\OFFLINE\\WINDOWS\\SYSTEM\\IOSUBSYS\\disk.pdr","OFFLINE DISK");
 mock_put("D:\\OFFLINE\\WINDOWS\\SYSTEM32\\DRIVERS\\scsi.sys","OFFLINE WDM");
 mock_put("C:\\WINDOWS\\SYSTEM32\\DRIVERS\\scsi.sys","HOST WDM");
 mock_put("D:\\OFFLINE\\WINDOWS\\SYSTEM.INI","OFFLINE SETTINGS");
 mock_put("C:\\WINDOWS\\SYSTEM.INI","HOST SETTINGS");
 CHECK(execute_operation()==EXIT_OK && g.snapshot_copied==4);
 { char *s=mock_read("D:\\ARCHIVE\\BAK0001\\SNAPSHOT\\SYSTEM32\\DRIVERS\\scsi.sys");
   CHECK(s && !strcmp(s,"OFFLINE WDM")); free(s); }
 { char *s=mock_read("D:\\ARCHIVE\\BAK0001\\SNAPSHOT\\SYSTEM.INI");
   CHECK(s && !strcmp(s,"OFFLINE SETTINGS")); free(s); }
 { char *s=mock_read("D:\\ARCHIVE\\BAK0001\\SNAPSHOT\\SYSTEM\\VMM32.VXD");
   CHECK(s && !strcmp(s,"OFFLINE")); free(s); }

}
static void format_fuzz(void) {
 unsigned char *good,*bad; U32 size,i,j;
 reset(); good=fixture("system.dat",&size); bad=malloc(size); CHECK(bad!=0);
 for(i=0;i<4000;++i) { U32 length=size; memcpy(bad,good,size); if(i%3==0) length=next_random()%size; else for(j=0;j<1+i%8;++j) bad[next_random()%size]^=(unsigned char)(next_random()|1); mock_putn("C:\\FUZZ\\registry.dat",bad,length); (void)offline_open("C:\\FUZZ\\registry.dat"); offline_close(); CHECK(!g.offline&&!g.fatal); }
 free(good); free(bad);
 good=fixture("recover.cab",&size); bad=malloc(size); CHECK(bad!=0);
 for(i=0;i<5000;++i) { U32 length=size; memcpy(bad,good,size); if(i%3==0) length=next_random()%size; else for(j=0;j<1+i%8;++j) bad[next_random()%size]^=(unsigned char)(next_random()|1); mock_putn("C:\\FUZZ\\cab.cab",bad,length); (void)cab_extract_file("C:\\FUZZ\\cab.cab","media\\payload.vxd","C:\\FUZZ\\output.bin"); DeleteFileA("C:\\FUZZ\\output.bin"); CHECK(!g.fatal); }
 free(good); free(bad);
 { char *manifest=mock_read("D:\\OFFLINEBACKUPS\\BAK0001\\MANIFEST.DSV"); CHECK(manifest!=0); size=(U32)strlen(manifest); bad=malloc(size); CHECK(bad!=0);
  for(i=0;i<5000;++i) { U32 length=size; BackupManifest *m; memcpy(bad,manifest,size); if(i%3==0) length=next_random()%size; else for(j=0;j<1+i%8;++j) bad[next_random()%size]^=(unsigned char)(next_random()|1); mock_putn("C:\\FUZZ\\MANIFEST.DSV",bad,length); m=read_portable_manifest("C:\\FUZZ"); free_portable_manifest(m); CHECK(!g.fatal); }
  free(manifest); free(bad);
 }
}
int main(void) {
 char temporary[]="build/9xdriversbkp-formats-XXXXXX"; CHECK(mkdtemp(temporary)!=0); mock_init(temporary); reset(); mock_put("C:\\WINDOWS\\SYSTEM\\host.txt","HOST"); deflate_tests(); cab_tests(); creg_tests(); format_fuzz(); finish_resources();
 printf("PASS: %u assertions, including 150 zlib cases, 10000 DEFLATE, 4000 CREG, 5000 CAB and 5000 manifest mutation cases.\n",tests); printf("Fixture output: %s\n",temporary); return 0;
}
