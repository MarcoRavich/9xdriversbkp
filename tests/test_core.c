#include <stdio.h>
#include <stdlib.h>
#include "../src/core.h"
static unsigned tests,allocations;
void *mem_alloc(U32 n) { void *p=calloc(1,n?n:1); if(p) ++allocations; return p; }
void mem_free(void *p) { if(p) { --allocations; free(p); } }
#define CHECK(x) do { ++tests; if(!(x)) { fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x); exit(1); } }while(0)
int main(void) {
 char out[512],tiny[3]; Inf *inf; InfSection *section; InfLine *line;
 const char *text="; header\r\n[Version]\r\nSignature=\"$CHICAGO$\"\r\n[Install]\r\nCopyFiles = %List%, \\\r\n @one.vxd ; end\r\n[Payload]\r\ninstalled.vxd,source.vxd,,0\r\n\"comma,file.dll\",,,2\r\n[Payload]\r\nlast.sys\r\n[Strings]\r\nList=\"Payload\"\r\nNested=\"%List%-suffix\"\r\nLoop=\"%Loop%\"\r\nSemicolon=\"a;b\"\r\n";
 CHECK(same("AbC","abc")); CHECK(!same("ab","abc")); CHECK(starts("ABCDE","ab")); CHECK(!starts("ab","abc")); CHECK(contains("Install.NT",".nt"));
 CHECK(scopy(out,sizeof(out),"hello")); CHECK(scat(out,sizeof(out)," world")); CHECK(same(out,"hello world")); CHECK(!scopy(tiny,sizeof(tiny),"long")); CHECK(tiny[0]==0);
 CHECK(csv_field("a,\"b,c\",,d",1,out,sizeof(out))==1&&same(out,"b,c"));
 CHECK(csv_field("a,\"b,c\",,d",2,out,sizeof(out))==1&&!out[0]);
 CHECK(csv_field("a,",1,out,sizeof(out))==1&&!out[0]);
 CHECK(csv_field("a",1,out,sizeof(out))==0);
 CHECK(csv_field("\"unterminated",0,out,sizeof(out))==-1);
 CHECK(csv_field("\"a\"\"b\"",0,out,sizeof(out))==1&&same(out,"a\"b"));
 CHECK(csv_field("abcd",0,tiny,sizeof(tiny))==-1);
 CHECK(safe_relative("drivers\\abc.sys")); CHECK(safe_relative("a long name.dll"));
 CHECK(!safe_relative("..\\abc.sys")); CHECK(!safe_relative("a\\..\\b")); CHECK(!safe_relative("a\\.\\b"));
 CHECK(!safe_relative("C:\\abc.sys")); CHECK(!safe_relative("\\abc.sys")); CHECK(!safe_relative("\\\\srv\\a"));
 CHECK(!safe_relative("CLOCK$")); CHECK(!safe_relative("folder\\clock$.sys")); CHECK(safe_relative("folder\\clockwork.sys"));
 CHECK(!safe_relative("CON")); CHECK(!safe_relative("con.txt")); CHECK(!safe_relative("com1.sys")); CHECK(!safe_relative("LPT9.txt")); CHECK(safe_relative("com10.sys"));
 CHECK(!safe_relative("name.")); CHECK(!safe_relative("name ")); CHECK(!safe_relative("file:stream")); CHECK(!safe_relative("%unknown%")); CHECK(!safe_relative("a\\"));
 CHECK(path_join(out,"C:\\WINDOWS","SYSTEM")&&same(out,"C:\\WINDOWS\\SYSTEM"));
 number(4294967295U,out); CHECK(same(out,"4294967295")); hex32(0xdeadbeefU,out); CHECK(same(out,"DEADBEEF"));
 CHECK((crc_update(0xffffffffU,"123456789",9)^0xffffffffU)==0xcbf43926U);
 inf=inf_parse(text,slen(text)); CHECK(inf&&inf->error==0); CHECK(inf_section(inf,"payload")!=0);
 CHECK(same(inf_value(inf,"VERSION","signature"),"\"$CHICAGO$\""));
 CHECK(inf_expand(inf,"%Nested%",out,sizeof(out))&&same(out,"Payload-suffix"));
 CHECK(inf_expand(inf,"%Semicolon%",out,sizeof(out))&&same(out,"a;b"));
 CHECK(!inf_expand(inf,"%Missing%",out,sizeof(out))); CHECK(!inf_expand(inf,"%Loop%",out,sizeof(out))); CHECK(!inf_expand(inf,"%List",out,sizeof(out)));
 CHECK(inf_expand(inf,"100%%",out,sizeof(out))&&same(out,"100%"));
 CHECK(!inf_expand(inf,"%Nested%",tiny,sizeof(tiny)));
 CHECK(inf_value(inf,"Install","CopyFiles")&&contains(inf_value(inf,"Install","CopyFiles"),"@one.vxd"));
 section=inf_section(inf,"Payload"); line=section->first; CHECK(line&&same(line->value,"installed.vxd,source.vxd,,0")); line=line->next; CHECK(line&&contains(line->value,"comma,file.dll")); line=line->next; CHECK(line&&same(line->value,"last.sys")&&!line->next);
 inf_free(inf); CHECK(allocations==0);
 inf=inf_parse("\xff\xfeX\0",4); CHECK(inf&&inf->error==2); inf_free(inf);
 inf=inf_parse("[S]\na=\0b",8); CHECK(inf&&inf->error==2); inf_free(inf);
 inf=inf_parse("[broken\n",8); CHECK(inf&&inf->error==4); inf_free(inf);
 inf=inf_parse("[S]\na=\\",7); CHECK(inf&&inf->error==4); inf_free(inf);
 { char *longline=malloc(5000); memset(longline,'A',5000); inf=inf_parse(longline,5000); CHECK(inf&&inf->error==3); inf_free(inf); free(longline); }
 inf=inf_parse("\xef\xbb\xbf[S]\nx=y\n",11); CHECK(inf&&inf->error==0&&same(inf_value(inf,"S","x"),"y")); inf_free(inf);
 /* Deterministic malformed-input smoke fuzzing with sanitizers. */
 { unsigned r=12345,i,j; char b[512]; for(i=0;i<20000;++i) { unsigned len=(r=r*1664525U+1013904223U)%sizeof(b); for(j=0;j<len;++j) { r=r*1664525U+1013904223U; b[j]="[]\";=,\\% \r\nabc0123"[(r>>16)%19]; } inf=inf_parse(b,len); if(inf) { inf_expand(inf,"%a%",out,sizeof(out)); inf_free(inf); } CHECK(allocations==0); } }
 CHECK(allocations==0); printf("PASS: %u assertions, including 20000 malformed-input cases.\n",tests); return 0;
}
