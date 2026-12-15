#pragma once
void serviceOptions(){
  String j=String("{\"aprs\":")+int(opt.aprs)+",\"home\":"+int(opt.home)+
    ",\"id\":"+quoteJson(opt.call)+",\"minutes\":"+opt.minutes+
    ",\"lat\":"+String(opt.lat,6)+",\"lon\":"+String(opt.lon,6)+
    ",\"key\":"+quoteJson(opt.home?opt.key:"")+"}";
  reply(200,j);
}
bool decimalArg(const char *key,double limit,double &dest){
  String v=web.arg(key); v.replace(',','.');
  char *end;
  double x=strtod(v.c_str(),&end);
  if(!v.length()||*end||!isfinite(x)||fabs(x)>limit) return false;
  dest=x; return true;
}
void saveServices(){
  ServiceOptions next=opt;
  next.aprs=web.arg("aprs")=="1";
  next.home=web.arg("home")=="1";
  if(next.aprs){
    int minutes;
    String id=web.arg("id");id.trim();id.toUpperCase();
    String base=String(cfg.call);base.toUpperCase();
    if(base.indexOf('-')>0) base=base.substring(0,base.indexOf('-'));
    if(!validAprsCall(id.c_str()) || id.substring(0,id.indexOf('-'))!=base ||
       !decimalArg("lat",90,next.lat)||!decimalArg("lon",180,next.lon)||
       (!next.lat&&!next.lon)||!numberArg("minutes",10,120,minutes)||
       !field("passcode",next.pass,sizeof next.pass,true)|| !next.pass[0]||
       strspn(next.pass,"0123456789")!=strlen(next.pass)||atoi(next.pass)>32767){
      reply(400,quoteJson("APRS-IS"));return;
    }
    id.toCharArray(next.call,sizeof next.call);next.minutes=minutes;
  }
  if(web.arg("rotate")=="1") (randomKey()+randomKey()).toCharArray(next.key,sizeof next.key);
  if(!pauseForRestart()) return;
  if(prefs.putBytes("services",&next,sizeof next)!=sizeof next){
    restartPending=false;reply(500,"false");return;
  }
  restartSoon();
}
void integrationStatus(){
  Snapshot s;
  {Guard g;s=snap;}
  bool ready=cfg.tx&&cfg.ric&&s.radio&&s.ntp&&filtersReady&&txSlots(s.mask,cfg.slotSelection);
  reply(200,String("{\"ready\":")+int(ready)+",\"online\":"+int(s.mask!=0)+",\"tx\":"+s.tx+
        ",\"rx\":"+s.rx+",\"queue\":"+s.q+",\"radio\":"+int(s.radio)+
        ",\"ntp\":"+int(s.ntp)+",\"enabled\":"+int(cfg.tx)+
        ",\"mask\":"+txSlots(s.mask,cfg.slotSelection)+"}");
}
void submitLocal(){
  static unsigned lastPage=0;
  String type=web.arg("kind"), text=web.arg("text");
  if(!text.length()||text.length()>(type=="groups"?256u:120u)){reply(400,"false");return;}
  for(char c:text) if(c<32 || c>126){reply(400,"false");return;}
  if(type=="groups"){
    if(!web.arg("call").equalsIgnoreCase(cfg.call)){reply(400,"false");return;}
    groupList=text;groupAt=uptimeSec();reply(200,"true");return;
  }
  Page p{};
  p.kind=type=="weather"?WEATHER_MSG:type=="alert"?ALERT_MSG:LOCAL_MSG;
  if(type!="weather"&&type!="alert"&&type!="local"){reply(400,"false");return;}
  if(p.kind==WEATHER_MSG){weatherText=text;weatherAt=uptimeSec();}
  if(p.kind==ALERT_MSG){alertText=text;alertAt=uptimeSec();}
  if(web.arg("display")=="1"){reply(200,"true");return;}
  if(lastPage && millis()-lastPage<10000){reply(429,"false");return;}
  Snapshot s;
  {Guard g;s=snap;}
  if(!cfg.tx||!cfg.ric||!s.radio||!s.ntp||!txSlots(s.mask,cfg.slotSelection)||s.q>=48||restartPending){
    reply(409,"false");return;
  }
  p.ric=cfg.ric;p.fn=3;
  snprintf(p.msg,sizeof p.msg,"%s: %s",cfg.call,text.c_str());
  const char *reason=filtersReady?filters.check(webPattern,p.ric,p.msg):"FILTER ERR";
  if(reason){reply(422,quoteJson(reason));return;}
  if(xQueueSend(testQueue,&p,0)!=pdTRUE){reply(503,"false");return;}
  lastPage=millis();
  reply(202,"true");
}
void trafficApi(){
  Traffic::Summary s{};
  unsigned now=uptimeSec();
  if(traffic){Guard g;traffic->summarize(now,s);}
  String j;
  j.reserve(2500);
  j=String("{\"available\":")+int(traffic!=nullptr)+",\"rx\":"+s.rx+",\"tx\":"+s.tx+
    ",\"local\":"+s.local+",\"lost\":"+s.failed+",\"filtered\":"+s.filtered+
    ",\"groups\":"+quoteJson(groupList.c_str())+",\"groupAge\":"+(now-groupAt)+
    ",\"weather\":"+quoteJson(weatherText.c_str())+",\"weatherAge\":"+(now-weatherAt)+
    ",\"alert\":"+quoteJson(alertText.c_str())+",\"alertAge\":"+(now-alertAt)+
    ",\"aprs\":"+aprsStatus.load()+",\"last\":"+(now-beaconAt.load())+
    ",\"duration\":[";
  for(unsigned i=0;i<16;i++){if(i)j+=',';j+=s.duration[i];}
  j+="],\"hours\":[";
  for(unsigned i=0;i<24;i++){if(i)j+=',';j+=s.hours[i];}
  j+="],\"rics\":[";
  bool comma=false;
  for(unsigned i=0;i<33;i++){
    if(!s.in[i]&&!s.out[i])continue;
    if(comma)j+=',';
    comma=true;
    j+="["+String(i==32?-1:int(s.ric[i]))+","+s.in[i]+","+s.out[i]+"]";
  }
  reply(200,j+"]}");
}
