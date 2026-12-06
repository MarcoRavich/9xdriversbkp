#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mock_win32.h"
static unsigned tests;
#define CHECK(x) do { ++tests; if(!(x)) { fprintf(stderr,"FAIL advanced line %d: %s\n",__LINE__,#x); exit(1); } }while(0)
static void reset(void) {
 finish_resources(); memset(&g,0,sizeof(g)); memset(&opt,0,sizeof(opt)); opt.orphans=1; opt.offline_minor=-1;
 g_heap=GetProcessHeap(); strcpy(g.windows,"C:\\WINDOWS"); strcpy(g.system,"C:\\WINDOWS\\SYSTEM"); strcpy(g.host_windows,g.windows); strcpy(g.host_system,g.system); g.os_minor=10; g.host_compatible=1;
}
static void checksum_string(const char *s,const char *expected) { SHA256 h; char hex[65]; sha_init(&h); sha_update(&h,s,(U32)strlen(s)); sha_finish(&h,hex); CHECK(!strcmp(hex,expected)); }
static void sha_tests(void) {
 SHA256 h; char buf[1000],hex[65]; unsigned i;
 checksum_string("","E3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855");
 checksum_string("abc","BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD");
 checksum_string("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq","248D6A61D20638B8E5C026930C3E6039A33CE45964FF2167F6ECEDD419DB06C1");
 memset(buf,'a',sizeof(buf)); sha_init(&h); for(i=0;i<1000;++i) sha_update(&h,buf,sizeof(buf)); sha_finish(&h,hex); CHECK(!strcmp(hex,"CDC76E5C9914FB9281A1C7E284D73E67F1809A48A497200E046D39CCC7112CD0"));
 sha_init(&h); sha_update(&h,"a",1); sha_update(&h,"",0); sha_update(&h,"bc",2); sha_finish(&h,hex); CHECK(!strcmp(hex,"BA7816BF8F01CFEA414140DE5DAE2223B00361A396177A9CB410FF61F20015AD"));
}
static void option_tests(void) {
 Options o; char error[256]; unsigned i;
 const char *invalid[]={"drvs /out C:\\BACKUP","drvs /backup","drvs /backup /out C:\\A /out C:\\B","drvs /backup /out C:\\B /verify /input C:\\X","drvs /verify /input C:\\B /out C:\\D","drvs /compare /input C:\\B /out C:\\D","drvs /backup /out C:\\B /ids 0","drvs /backup /out C:\\B /ids 01","drvs /backup /out C:\\B /ids 4097","drvs /backup /out C:\\B /ids 1,","drvs /backup /out C:\\B /ids 1,,2","drvs /backup /out \"unterminated","drvs /what","drvs /backup /out C:\\B /allow-partial","drvs /verify /input C:\\B /class Media","drvs /list /out C:\\B /media D:\\","drvs /backup /out C:\\B /offline-os 98","drvs /backup /out C:\\B /offline C:\\W /offline-os 2000","drvs /prepare /input C:\\B /out C:\\P /offline C:\\W"};
 CHECK(parse_options("\"C:\\TOOLS\\9xdriversbkp.exe\"",&o,error,sizeof(error))&&!o.cli&&o.orphans&&o.offline_minor==-1);
 CHECK(parse_options("\"C:\\TOOLS X\\9xdriversbkp.exe\" /backup /out \"D:\\My backups\" /ids 1,3,4096 /media \"E:\\\\\" /media F:\\OEM /no-orphans /exclude-microsoft /log C:\\LOGS\\new.txt",&o,error,sizeof(error)));
 CHECK(o.cli&&o.operation==OP_BACKUP&&!o.orphans&&o.exclude_microsoft&&o.media_count==2);
 CHECK(!strcmp(o.out,"D:\\My backups")&&!strcmp(o.media[0],"E:\\")&&!strcmp(o.ids,"1,3,4096"));
 CHECK(parse_options("drvs --prepare --input C:\\B --out C:\\P --allow-partial --class Media",&o,error,sizeof(error))&&o.allow_partial&&o.operation==OP_PREPARE);
 CHECK(parse_options("drvs /backup /out C:\\B /offline D:\\W /offline-os me /original-windows C:\\WINDOWS",&o,error,sizeof(error))&&o.offline_minor==90);
 CHECK(parse_options("drvs /verify /input C:\\B",&o,error,sizeof(error))&&o.operation==OP_VERIFY);
 CHECK(parse_options("drvs /compare /input C:\\B /other C:\\A /out C:\\R",&o,error,sizeof(error))&&o.operation==OP_COMPARE);
 for(i=0;i<sizeof(invalid)/sizeof(invalid[0]);++i) CHECK(!parse_options(invalid[i],&o,error,sizeof(error)));
}
static void add_package(unsigned id,const char *key,const char *version,const char *payload,const char *state) {
 Device *d=mem_alloc(sizeof(*d)); char relative[260],full[260]; CHECK(d!=0); d->id=id; d->selected=d->linked=1;
 strcpy(d->key,key); strcpy(d->class_name,"MEDIA"); strcpy(d->description,"Example \t \"Driver\"\r\nDevice"); strcpy(d->provider,"Example Vendor"); strcpy(d->version,version); strcpy(d->date,"12/03/2026"); strcpy(d->infname,"sample.inf"); strcpy(d->section,"Install"); strcpy(d->hardware,"PCI\\SYNTHETIC|PCI\\ALT"); strcpy(d->state,state);
 if(g.last) g.last->next=d; else g.devices=d; g.last=d; ++g.devicecount;
 snprintf(relative,sizeof(relative),"D%u\\PACKAGE\\sample.inf",id); CHECK(path_join(full,g.run,relative)); mock_put(full,"[Version]\nSignature=\"$CHICAGO$\"\n[Install]\nCopyFiles=@payload.vxd\n");
 snprintf(relative,sizeof(relative),"D%u\\PACKAGE\\payload.vxd",id); CHECK(path_join(full,g.run,relative)); mock_put(full,payload);
}
static void backup_fixture(const char *root,const char *state,int variant) {
 reset(); strcpy(g.run,root);
 add_package(variant==1?2:1,"MEDIA\\0000",variant==2?"2.0":"1.0",variant==2?"CHANGED":"ORIGINAL",same(state,"COMPLETE")?"COPIED_UNTESTED":"PARTIAL");
 if(variant==2) add_package(3,"MEDIA\\0001","1.0","SECOND","COPIED_UNTESTED");
 mock_putn("C:\\unused.txt","",0);
 CHECK(write_portable_manifest(state)); release_devices();
}
static void manifest_tests(void) {
 char *old,*corrupt; BackupManifest *m; char path[260];
 backup_fixture("C:\\BACKUPS\\A","COMPLETE",0); reset(); CHECK(verify_backup("C:\\BACKUPS\\A")==EXIT_OK);
 m=read_portable_manifest("C:\\BACKUPS\\A"); CHECK(m&&m->files==2&&m->packages==1&&!strcmp(m->pkgs->description,"Example \t \"Driver\"\r\nDevice"));
 m->pkgs->hardware[0]=0;
 CHECK(load_manifest_selection(m) && g.devices->linked && !*g.devices->hardware);
 release_devices(); g.devicecount=0;
 free_portable_manifest(m);
 CHECK(CreateDirectoryA("D:\\",0)); CHECK(MoveFileA("C:\\BACKUPS\\A","D:\\MOVED")); CHECK(verify_backup("D:\\MOVED")==EXIT_OK);
 mock_put("D:\\MOVED\\WORKING.TXT","Interrupted"); CHECK(verify_backup("D:\\MOVED")==EXIT_PARTIAL); CHECK(DeleteFileA("D:\\MOVED\\WORKING.TXT"));
 mock_put("D:\\MOVED\\D1\\PACKAGE\\payload.vxd","MODIFIED"); CHECK(verify_backup("D:\\MOVED")==EXIT_ERROR); mock_put("D:\\MOVED\\D1\\PACKAGE\\payload.vxd","ORIGINAL"); CHECK(verify_backup("D:\\MOVED")==EXIT_OK);
 mock_put("D:\\MOVED\\UNEXPECTED.EXE","NEW"); CHECK(verify_backup("D:\\MOVED")==EXIT_ERROR); CHECK(DeleteFileA("D:\\MOVED\\UNEXPECTED.EXE"));
 CHECK(DeleteFileA("D:\\MOVED\\D1\\PACKAGE\\payload.vxd")); CHECK(verify_backup("D:\\MOVED")==EXIT_ERROR); mock_put("D:\\MOVED\\D1\\PACKAGE\\payload.vxd","ORIGINAL");
 old=mock_read("D:\\MOVED\\MANIFEST.DSV"); CHECK(old!=0); corrupt=strdup(old); CHECK(corrupt!=0);
 corrupt[0]='X'; mock_put("D:\\MOVED\\MANIFEST.DSV",corrupt); CHECK(!read_portable_manifest("D:\\MOVED")); free(corrupt);
 mock_put("D:\\MOVED\\MANIFEST.DSV",old); CHECK(verify_backup("D:\\MOVED")==EXIT_OK);
 /* The bounded non-executable parser rejects path traversal, numeric overflow and broken trailer counts. */
 { const char *bad[]={
 "DS9X\t1\r\nS\tCOMPLETE\r\nO\t9x-4.10\r\nF\t-\t..\\\\escape\t1\tAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\nZ\t1\t0\r\n",
 "DS9X\t1\r\nS\tCOMPLETE\r\nO\t9x-4.10\r\nF\t-\ta.txt\t4294967296\tAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\nZ\t1\t0\r\n",
 "DS9X\t1\r\nS\tCOMPLETE\r\nO\t9x-4.10\r\nF\t-\ta.txt\t1\tAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\nF\t-\tA.TXT\t1\tAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\nZ\t2\t0\r\n",
 "DS9X\t1\r\nS\tCOMPLETE\r\nO\t9x-4.10\r\nF\t-\tC:\\\\outside\t1\tAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\nZ\t1\t0\r\n",
 "DS9X\t1\r\nS\tCOMPLETE\r\nO\t9x-4.10\r\nF\t-\ta.txt\t1\tAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\nZ\t2\t0\r\n",
 "DS9X\t1\r\nS\tCOMPLETE\r\nO\t9x-4.10\r\nF\t-\tD1\\\\PACKAGE\\\\sample.inf\t1\tAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA\r\nZ\t1\t0\r\n"
 }; unsigned i; for(i=0;i<sizeof(bad)/sizeof(bad[0]);++i) { mock_put("D:\\MOVED\\MANIFEST.DSV",bad[i]); CHECK(!read_portable_manifest("D:\\MOVED")); } }
 mock_put("D:\\MOVED\\MANIFEST.DSV",old); free(old); CHECK(verify_backup("D:\\MOVED")==EXIT_OK);
 g.cancel=1; CHECK(verify_backup("D:\\MOVED")==EXIT_CANCEL); g.cancel=0;
 backup_fixture("C:\\BACKUPS\\PARTIAL","PARTIAL",0); reset(); CHECK(verify_backup("C:\\BACKUPS\\PARTIAL")==EXIT_PARTIAL);
 backup_fixture("C:\\BACKUPS\\SAME","COMPLETE",1); reset(); strcpy(g.outbase,"C:\\COMPARE"); CHECK(compare_backups("D:\\MOVED","C:\\BACKUPS\\SAME",g.outbase)==EXIT_OK);
 CHECK(path_join(path,g.result,"COMPARE.CSV")); old=mock_read(path); CHECK(old&&!strstr(old,"CHANGED")&&!strstr(old,"ADDED")&&!strstr(old,"REMOVED")); free(old);
 backup_fixture("C:\\BACKUPS\\CHANGED","COMPLETE",2); reset(); strcpy(g.outbase,"C:\\COMPARE"); CHECK(compare_backups("D:\\MOVED","C:\\BACKUPS\\CHANGED",g.outbase)==EXIT_DIFFERENT);
 CHECK(path_join(path,g.result,"COMPARE.CSV")); old=mock_read(path); CHECK(old&&strstr(old,"CHANGED")&&strstr(old,"ADDED")); free(old);
 reset(); CHECK(compare_backups("C:\\BACKUPS\\CHANGED","D:\\MOVED","C:\\COMPARE")==EXIT_DIFFERENT);
 reset(); CHECK(compare_backups("C:\\BACKUPS\\PARTIAL","D:\\MOVED","C:\\COMPARE")==EXIT_PARTIAL);
 reset(); g.host_compatible=0; CHECK(prepare_restore("D:\\MOVED","C:\\PREPARED")==EXIT_OK); CHECK(!strcmp(g.result,"C:\\PREPARED\\PRE0001")); CHECK(verify_backup(g.result)==EXIT_OK); CHECK(is_file("C:\\PREPARED\\PRE0001\\D1\\PACKAGE\\payload.vxd")); CHECK(is_file("C:\\PREPARED\\PRE0001\\RESTORE.TXT"));
 reset(); g.host_compatible=0; CHECK(prepare_restore("C:\\BACKUPS\\PARTIAL","C:\\PREPARED")==EXIT_PARTIAL); CHECK(!*g.result&&!is_file("C:\\PREPARED\\PRE0002\\MANIFEST.DSV"));
 reset(); g.host_compatible=0; opt.allow_partial=1; CHECK(prepare_restore("C:\\BACKUPS\\PARTIAL","C:\\PREPARED")==EXIT_PARTIAL); CHECK(verify_backup(g.result)==EXIT_PARTIAL);
 reset(); g.host_compatible=0; strcpy(opt.ids,"3"); CHECK(prepare_restore("C:\\BACKUPS\\CHANGED","C:\\PREPARED")==EXIT_OK); CHECK(!is_file("C:\\PREPARED\\PRE0003\\D1\\PACKAGE\\payload.vxd")); CHECK(is_file("C:\\PREPARED\\PRE0003\\D3\\PACKAGE\\payload.vxd"));
 reset(); g.host_compatible=0; opt.operation=OP_BACKUP; strcpy(opt.out,"C:\\DENY"); CHECK(execute_operation()==EXIT_PLATFORM);
 reset(); opt.operation=OP_VERIFY; strcpy(opt.input,"D:\\MOVED"); strcpy(opt.log,"C:\\LOGS\\verify.txt"); CHECK(execute_operation()==EXIT_OK); CHECK(execute_operation()==EXIT_USAGE);
 reset(); opt.operation=OP_PREPARE; strcpy(opt.input,"D:\\MOVED"); strcpy(opt.out,"D:\\MOVED\\UNSAFE"); CHECK(execute_operation()==EXIT_USAGE);
 reset(); mock_fail_flush_to("COMPARE.CSV");
 CHECK(compare_backups("D:\\MOVED","C:\\BACKUPS\\SAME","C:\\FAULTCMP")==EXIT_ERROR);
 CHECK(is_file("C:\\FAULTCMP\\WRK0001\\WORKING.TXT") && !*g.result);
 mock_fail_flush_to(""); reset(); mock_fail_move(1);
 CHECK(compare_backups("D:\\MOVED","C:\\BACKUPS\\SAME","C:\\FAULTCMP")==EXIT_ERROR);
 CHECK(is_file("C:\\FAULTCMP\\WRK0002\\WORKING.TXT") && !*g.result);
 mock_fail_move(0);
 /* A version 1 run used Italian state, origin and marker tokens. */
 reset();
 mock_put("C:\\OLD\\D1\\PACKAGE\\sample.inf","");
 mock_put("C:\\OLD\\MANIFEST.DSV","DS9X\t1\r\nS\tCOMPLETO\r\nO\t9x-4.10\r\n"
          "P\tD1\tMedia\\\\0001\tMedia\tLegacy\tVendor\t\t\tsample.inf\tInstall\t\tCOPIATO_NON_COLLAUDATO\tCLASSE\r\n"
          "F\tD1\tD1\\\\PACKAGE\\\\sample.inf\t0\tE3B0C44298FC1C149AFBF4C8996FB92427AE41E4649B934CA495991B7852B855\r\nZ\t1\t1\r\n");
 m=read_portable_manifest("C:\\OLD");
 CHECK(m && load_manifest_selection(m) && !g.devices->linked && g.devices->id==1);
 free_portable_manifest(m); release_devices(); g.devicecount=0;
 CHECK(verify_backup("C:\\OLD")==EXIT_OK);
 mock_put("C:\\OLD\\IN_CORSO.TXT","legacy marker");
 CHECK(verify_backup("C:\\OLD")==EXIT_PARTIAL);

}
int main(void) {
 char temporary[]="build/9xdriversbkp-advanced-XXXXXX"; CHECK(mkdtemp(temporary)!=0); mock_init(temporary); reset(); mock_put("C:\\WINDOWS\\SYSTEM\\host.txt","HOST"); sha_tests(); option_tests(); manifest_tests(); finish_resources();
 printf("PASS: %u advanced SHA-256/options/manifest/verify/compare/prepare assertions.\n",tests); printf("Fixture output: %s\n",temporary); return 0;
}
