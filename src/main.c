/* OFF for AuroraOS: first-launch extraction of the embedded full game. */
#include <aurora_app.h>
#include <zlib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/stat.h>
#define OFFPKG_MAGIC "OFFPKG01"
#define APP_HEADER_SIZE 36u
#define AIC1_SIZE 2056u
#define IO_CHUNK 4096u

static int valid_off_game(const char *root) {
 char path[768]; FILE *f;
 if(!root||!*root)return 0;
 if(snprintf(path,sizeof(path),"%s/RPG_RT.ldb",root)>=(int)sizeof(path))return 0;
 f=fopen(path,"rb"); if(!f)return 0; fclose(f);
 if(snprintf(path,sizeof(path),"%s/RPG_RT.lmt",root)>=(int)sizeof(path))return 0;
 f=fopen(path,"rb"); if(!f)return 0; fclose(f); return 1;
}
static int read_u16(FILE *f,uint16_t *v) {
 unsigned char b[2]; if(fread(b,1,2,f)!=2)return 0;
 *v=(uint16_t)(b[0]|((uint16_t)b[1]<<8)); return 1;
}
static int read_u32(FILE *f,uint32_t *v) {
 unsigned char b[4]; if(fread(b,1,4,f)!=4)return 0;
 *v=(uint32_t)b[0]|((uint32_t)b[1]<<8)|((uint32_t)b[2]<<16)|((uint32_t)b[3]<<24); return 1;
}
static int make_dirs_for(const char *path) {
 char tmp[1024]; size_t i,n=strlen(path);
 if(n>=sizeof(tmp))return 0; memcpy(tmp,path,n+1);
 for(i=1;i<n;i++) if(tmp[i]=='/') { tmp[i]='\\0'; mkdir(tmp,0777); tmp[i]='/'; }
 return 1;
}
static int safe_path(const char *p) {
 return p&&*p&&p[0]!='/'&&p[0]!='\\'&&!strstr(p,"..")&&!strchr(p,'\\')&&!strchr(p,':');
}
static int inflate_entry(FILE *src,FILE *dst,uint32_t packed_size,uint32_t raw_size) {
 z_stream z; unsigned char in[IO_CHUNK],out[IO_CHUNK];
 uint32_t remaining=packed_size; int status=Z_OK; uint64_t written=0;
 memset(&z,0,sizeof(z)); if(inflateInit(&z)!=Z_OK)return 0;
 while(status!=Z_STREAM_END) {
  if(z.avail_in==0&&remaining) {
   unsigned take=remaining>IO_CHUNK?IO_CHUNK:remaining;
   size_t got=fread(in,1,take,src);
   if(got!=take){inflateEnd(&z);return 0;}
   remaining-=(uint32_t)got; z.next_in=in; z.avail_in=(uInt)got;
  }
  z.next_out=out; z.avail_out=IO_CHUNK; status=inflate(&z,Z_NO_FLUSH);
  if(status!=Z_OK&&status!=Z_STREAM_END){inflateEnd(&z);return 0;}
  size_t produced=IO_CHUNK-z.avail_out;
  if(produced&&fwrite(out,1,produced,dst)!=produced){inflateEnd(&z);return 0;}
  written+=produced;
  if(z.avail_in==0&&remaining==0&&status!=Z_STREAM_END&&produced==0){inflateEnd(&z);return 0;}
 }
 inflateEnd(&z);
 return remaining==0&&written==raw_size;
}
static int extract_embedded_game(const char *root) {
 FILE *app=NULL; unsigned char magic[8]; uint32_t code_size,count,i;
 const char *binary=app_path();
 if(!binary||!(app=fopen(binary,"rb")))return 0;
 if(fseek(app,8,SEEK_SET)!=0||!read_u32(app,&code_size))goto fail;
 if(fseek(app,(long)(APP_HEADER_SIZE+(uint64_t)code_size+AIC1_SIZE),SEEK_SET)!=0)goto fail;
 if(fread(magic,1,8,app)!=8||memcmp(magic,OFFPKG_MAGIC,8)!=0||!read_u32(app,&count)||count>20000)goto fail;
 for(i=0;i<count;i++) {
  uint16_t path_len,reserved; uint32_t raw_size,packed_size;
  char rel[768],dest[1024]; FILE *out; int ok;
  if(!read_u16(app,&path_len)||!read_u16(app,&reserved)||!read_u32(app,&raw_size)||!read_u32(app,&packed_size))goto fail;
  if(!path_len||path_len>=sizeof(rel)||raw_size>64u*1024u*1024u||packed_size>64u*1024u*1024u)goto fail;
  if(fread(rel,1,path_len,app)!=path_len)goto fail; rel[path_len]='\\0';
  if(!safe_path(rel)||snprintf(dest,sizeof(dest),"%s/%s",root,rel)>=(int)sizeof(dest))goto fail;
  if(!make_dirs_for(dest))goto fail;
  out=fopen(dest,"wb"); if(!out)goto fail;
  ok=inflate_entry(app,out,packed_size,raw_size);
  if(fclose(out)!=0)ok=0;
  if(!ok)goto fail;
 }
 fclose(app);
 return valid_off_game(root);
fail:
 if(app)fclose(app);
 return 0;
}
int off_choose_game_directory(char *out,size_t cap) {
 const char *root=app_dir();
 if(!out||!cap||!root||snprintf(out,cap,"%s",root)>=(int)cap)return 0;
 if(valid_off_game(root))return 1;
 return extract_embedded_game(root)&&valid_off_game(root);
}
int off_easyrpg_application_main(void);
int main(int argc,char **argv) { (void)argc;(void)argv; return off_easyrpg_application_main(); }
