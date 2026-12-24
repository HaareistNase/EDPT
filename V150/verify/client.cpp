#include <windows.h>
#include <cstdio>
#include <cstddef>
#include "channel.h"
int main(){
 unsigned char raw[712];
 FILE* file=fopen("poses.bin","rb");if(!file)return 1;
 double d[]={0,1,0},rgb[]={1200,1100,900};
 int n=0,ok=0;
 while(fread(raw,1,712,file)==712){
  auto& c=sync100::channel;
  if(c.submit(raw,d,rgb)){
   if(c.data->status!=5)return 5;unsigned hits=0;
   for(unsigned j=3;j<sync100::imageBytes;j+=4)hits+=c.data->rgba[j]&1;
   for(unsigned j=3;j<sync100::imageBytes;j+=4){
    unsigned v=c.data->rgba[j];if(v&&(!(v&1)||v<3||v>67))return 3;
   }
   if(hits>0){ok++;c.data->applied++;}
  }
  n++;
 }
 printf("accepted %d of %d\n",ok,n);
 return ok<15;
}
