#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

inline bool validAprsCall(const char *id) {
  unsigned n=0;
  while ((id[n]>='A'&&id[n]<='Z')||(id[n]>='0'&&id[n]<='9')) n++;
  if (!n || n>6 || id[n]!='-' || id[n+1]<'1'||id[n+1]>'9') return false;
  char *end;
  long ssid=strtol(id+n+1,&end,10);
  return !*end && ssid<=15;
}
inline void coordinate(char *out,double deg,bool lon){
  int value=int(fabs(deg)*6000+0.5);
  snprintf(out,20,"%0*d%02d.%02d%c",lon?3:2,value/6000,value/100%60,value%100,
           lon?(deg<0?'W':'E'):(deg<0?'S':'N'));
}
inline void packet(char *out,size_t cap,const char *id,double lat,double lon,unsigned hz){
  char a[20],b[20];
  coordinate(a,lat,false);coordinate(b,lon,true);
  snprintf(out,cap,"%s>APRS,TCPIP*:!%s/%s]DAPNET POCSAG 1200 %u.%06u MHz",id,a,b,hz/1000000,hz%1000000);
}
inline bool verifiedLogin(const char *line,const char *id) {
  char expected[48];
  snprintf(expected,sizeof expected,"# logresp %s verified",id);
  size_t n=strlen(expected);
  return !strncmp(line,expected,n) && (!line[n] || line[n]==',' || line[n]==' ');
}
