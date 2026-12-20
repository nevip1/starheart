#include "cloud.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <esp_http_client.h>
#include <esp_crt_bundle.h>
#include <esp_random.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>
#include <cJSON.h>
#include <time.h>
#include <atomic>
#include <esp_sntp.h>
#include "star_time.h"

#define STARHEART_BUILD 25
#define STRINGIFY_(x) #x
#define STRINGIFY(x) STRINGIFY_(x)
namespace cloud {
static const char agent[]="starheart-143-prod:" STRINGIFY(STARHEART_BUILD) ":";
struct Look { int rev; uint16_t iris,pupil; bool enabled; };
struct Snapshot { int mood,bond,energy,curiosity,rev,iris,pupil; bool pocket,save; };
struct Login {char ssid[33],pass[65],token[65];};
static QueueHandle_t commands,views,stats,looks;
static Look active{};
static Preferences prefs;
static Login login{};
static Screen state;
static char account[26]="";
static void show(const char* title,const char* line="",const char* detail=""){
  snprintf(state.title,sizeof state.title,"%s",title);
  snprintf(state.line,sizeof state.line,"%s",line);
  snprintf(state.detail,sizeof state.detail,"%s",detail);
  state.linked=login.token[0]!=0;
  xQueueOverwrite(views,&state);
}
Screen screen(){Screen s;if(views)xQueuePeek(views,&s,0);return s;}
struct Command{Action action;int build;};
void send(Action a){Command c{a,0};if(commands&&a!=Install)xQueueSend(commands,&c,0);}
void approve(int version){Command c{Install,version};if(commands&&version>STARHEART_BUILD)xQueueSend(commands,&c,0);}
static Action receive(int *version=nullptr){
  Command c{None,0};xQueueReceive(commands,&c,0);
  if(version)*version=c.build;
  return c.action;
}
static void hex(char* dest,const uint8_t* src,int n){
  while(n--){snprintf(dest,3,"%02x",*src++);dest+=2;}
}
static String nonce(int n){
  uint8_t data[32];char buf[65];esp_fill_random(data,n);hex(buf,data,n);return String(buf);
}
static bool valid(const char* p,size_t n){
  return p && strlen(p)==n && strspn(p,"0123456789abcdef")==n;
}
struct Http {
  esp_http_client_handle_t h=nullptr;
  ~Http(){if(h)esp_http_client_cleanup(h);}
  int start(const String& path,const char* token=nullptr,const char* body=nullptr){
    String url="https://star.nevip.dev"+path;
    esp_http_client_config_t config{};
    config.url=url.c_str();config.timeout_ms=8000;
    config.crt_bundle_attach=esp_crt_bundle_attach;
    config.disable_auto_redirect=true;config.user_agent=agent;
    h=esp_http_client_init(&config);
    if(!h)return -1;
    int n=body?strlen(body):0;
    if(body){
      esp_http_client_set_method(h,HTTP_METHOD_POST);
      esp_http_client_set_header(h,"Content-Type","application/json");
      String auth=String("Bearer ")+token;
      esp_http_client_set_header(h,"Authorization",auth.c_str());
    }
    esp_http_client_set_header(h,"Accept-Encoding","identity");
    if(esp_http_client_open(h,n)!=ESP_OK)return -1;
    for(int i=0;i<n;){
      int w=esp_http_client_write(h,body+i,n-i);
      if(w<=0)return -1;
      i+=w;
    }
    if(esp_http_client_fetch_headers(h)<0)return -1;
    return esp_http_client_get_status_code(h);
  }
};
static int post(const char* path,const char* token,const char* body,cJSON** out=nullptr){
  Http client;
  int status=client.start(String("/api/")+path,token,body);
  if(status!=200||!out)return status;
  char json[768];
  int n=esp_http_client_read_response(client.h,json,sizeof(json)-1);
  if(n<=0||!esp_http_client_is_complete_data_received(client.h))return -1;
  json[n]=0;
  *out=cJSON_Parse(json);
  return *out?200:-1;
}
static bool install(int version,int size,const char* sha){
  auto slot=esp_ota_get_next_update_partition(nullptr);
  if(!slot||version<=STARHEART_BUILD||size<256||size>int(slot->size)||!valid(sha,64))return false;
  Http http;
  if(http.start(String("/releases/")+version+".bin")!=200)return false;
  esp_ota_handle_t ota;
  if(esp_ota_begin(slot,size,&ota)!=ESP_OK)return false;
  mbedtls_sha256_context ctx;
  mbedtls_sha256_init(&ctx);
  bool ok=mbedtls_sha256_starts(&ctx,0)==0;
  uint8_t digest[32];char hash[65],chunk[2048];
  for(int at=0;ok&&at<size;){
    int n=esp_http_client_read(http.h,chunk,min(size-at,int(sizeof chunk)));
    ok=n>0&&mbedtls_sha256_update(&ctx,(uint8_t*)chunk,n)==0&&esp_ota_write(ota,chunk,n)==ESP_OK;
    if(!ok)break;
    int percent=100*at/size;at+=n;
    if(100*at/size!=percent){
      char msg[24];snprintf(msg,sizeof msg,"%d PERCENT",100*at/size);
      show("UPDATE LAEUFT",msg,"AM KABEL LASSEN");
    }
  }
  ok=ok&&mbedtls_sha256_finish(&ctx,digest)==0;
  mbedtls_sha256_free(&ctx);
  if(ok){hex(hash,digest,32);ok=strcmp(sha,hash)==0;}
  if(!ok){esp_ota_abort(ota);return false;}
  return esp_ota_end(ota)==ESP_OK&&esp_ota_set_boot_partition(slot)==ESP_OK;
}
static void radioOff(){WiFi.mode(WIFI_OFF);}
// Never touch Wire from the network task.
static std::atomic<bool> synced{false};
bool takeTimeSync(){return synced.exchange(false);}
static void syncedTime(struct timeval*){synced.store(true);}
static bool connect(const Login& l){
  WiFi.mode(WIFI_STA);
  WiFi.begin(l.ssid,l.pass);
  for(int i=0;i<80&&WiFi.status()!=WL_CONNECTED;i++)delay(200);
  if(WiFi.status()!=WL_CONNECTED)return false;
  sntp_set_time_sync_notification_cb(syncedTime);
  configTzTime(starTime::zone,"pool.ntp.org","time.cloudflare.com");
  for(int i=0;i<50&&time(nullptr)<1700000000;i++)delay(200);
  return time(nullptr)>=1700000000;
}
static void resetLook(){Look l{};xQueueOverwrite(looks,&l);}
static void clearLogin(){
  prefs.remove("login");login={};state={};account[0]=0;resetLook();radioOff();show("UNGEKOPPELT","STAR.NEVIP.DEV");
}
static bool portal(Login& next){
  static unsigned attempt=0;
  static const uint8_t channels[]={6,1,11};
  const IPAddress ip(192,168,4,1);
  String name,pwd,nonceValue;
  bool active=false;
  for(int tries=0;tries<3&&!active;tries++){
    const uint8_t channel=channels[attempt++%3];
    if(tries)radioOff();
    delay(200);
    if(!WiFi.mode(WIFI_AP)){Serial.println("Setup: AP mode failed");continue;}
    name="STARHEART"+nonce(2);pwd=nonce(6);nonceValue=nonce(12);
    name.toUpperCase();pwd.toUpperCase();
    if(!WiFi.softAPConfig(ip,ip,IPAddress(255,255,255,0))||
       !WiFi.softAP(name.c_str(),pwd.c_str(),channel,false,1)){
      Serial.printf("Setup: AP config failed on channel %u\n",channel);continue;
    }
    for(int i=0;i<20&&!active;i++){
      delay(100);
      wifi_config_t cfg{};
      active=esp_wifi_get_config(WIFI_IF_AP,&cfg)==ESP_OK&&
        cfg.ap.ssid_hidden==0&&cfg.ap.channel==channel&&
        strncmp((const char*)cfg.ap.ssid,name.c_str(),sizeof cfg.ap.ssid)==0&&
        WiFi.softAPIP()==ip;
    }
    Serial.printf("Setup: channel %u, AP %s\n",channel,active?"ready":"not ready");
  }
  if(!active){show("WLAN FEHLER","STROM PRUEFEN","ERNEUT EINRICHTEN");return false;}
  WebServer server(80);
  DNSServer dns;
  bool ready=false;
  // Phones probe a made-up address to detect captive networks. Answering every
  // name with our own IP and redirecting to the form opens the setup page by itself.
  auto redirect=[&](){
    server.sendHeader("Location","http://192.168.4.1/");
    server.sendHeader("Cache-Control","no-store");
    server.send(302,"text/plain","");
  };
  server.onNotFound([&](){if(server.method()==HTTP_GET||server.method()==HTTP_HEAD)redirect();else server.send(404);});
  server.on("/",HTTP_GET,[&](){
    if(server.hostHeader()!="192.168.4.1"){redirect();return;}
    server.sendHeader("Cache-Control","no-store");
    server.sendHeader("X-Frame-Options","DENY");
    String form=R"html(<!doctype html><meta name=viewport content="width=device-width, initial-scale=1">
<style>body{font:18px system-ui;background:#eeedff;color:#17132d;max-width:380px;margin:8vh auto;padding:20px}
input,button{display:block;width:100%;padding:16px;border:0;border-radius:16px;box-sizing:border-box;font:inherit;margin:8px 0 20px}button{background:#211c35;color:white}</style>
<h1>Starheart &#10022;</h1>Mit deinem Stern verbunden! Gib dein 2,4-GHz-WLAN ein. Das WLAN-Passwort bleibt auf dem Stern. Gib hier nie dein Starheart-Passwort ein. Danach zeigt dein Stern einen Code.<p>
<form method=post autocomplete=off><label>WLAN-Name<input name=s required maxlength=32 autocapitalize=none></label>
<label>WLAN-Passwort<input name=p type=password maxlength=64></label>)html";
    form+="<input type=hidden name=n value='"+nonceValue+"'><button>Am Stern weiter</button></form>";
    server.send(200,"text/html",form);
  });
  server.on("/",HTTP_POST,[&](){
    if(server.hostHeader()!="192.168.4.1"||server.arg("n")!=nonceValue){server.send(403);return;}
    String ssid=server.arg("s"),pass=server.arg("p");
    if(!ssid.length()||ssid.length()>32||pass.length()>64){
      server.send(400,"text/plain","WLAN-Name und Passwort pruefen und erneut versuchen.");return;
    }
    ssid.toCharArray(next.ssid,sizeof next.ssid);pass.toCharArray(next.pass,sizeof next.pass);
    server.send(200,"text/plain",login.token[0]?"Am Stern bestaetigen und dein Handy wieder mit dem Internet verbinden.":"Fertig! Verbinde dein Handy wieder mit dem Internet. Der Code steht auf deinem Stern.");ready=true;
  });
  dns.start(53,"*",ip);
  server.begin();state.portal=true;state.phone=false;
  show(name.c_str(),pwd.c_str(),"192.168.4.1");
  uint32_t start=millis();
  bool cancelled=false;
  while(!ready&&millis()-start<300000){
    if(receive()==Cancel){cancelled=true;break;}
    dns.processNextRequest();
    server.handleClient();
    bool joined=WiFi.softAPgetStationNum()>0;
    if(joined!=state.phone){
      state.phone=joined;
      xQueueOverwrite(views,&state);
    }
    delay(15);
  }
  if(ready)delay(300);
  server.stop();dns.stop();state.portal=false;state.phone=false;
  if(!ready)show(cancelled?"ABGEBROCHEN":"ZEIT ABGELAUFEN","ERNEUT EINRICHTEN");
  return ready;
}
// The star asks the service for a short code, shows it, and waits until the
// signed-in owner enters it on the website. Nothing has to be typed on the phone
// while it is joined to the offline setup network.
static bool linkAccount(Login& next){
  nonce(32).toCharArray(next.token,sizeof next.token);
  char code[8]="";
  auto present=[&](){
    char spaced[12],url[48];
    snprintf(spaced,sizeof spaced,"%.3s %.3s",code,code+3);
    snprintf(url,sizeof url,"https://star.nevip.dev/?link=%s",code);
    state.pairing=true;state.busy=false;
    show(spaced,"STAR.NEVIP.DEV",url);
  };
  uint32_t started=millis(),nextPoll=0;
  int failures=0,lastStatus=0;
  bool linked=false,cancelled=false;
  state.busy=true;show("HOLE CODE");
  while(!linked&&!cancelled&&millis()-started<600000&&failures<15){
    if(receive()==Cancel){cancelled=true;break;}
    delay(100);
    if(int32_t(millis()-nextPoll)<0)continue;
    nextPoll=millis()+3000;
    if(WiFi.status()!=WL_CONNECTED){
      failures++;lastStatus=-2;
      Serial.printf("Link: Wi-Fi down (status %d), attempt %d\n",int(WiFi.status()),failures);
      WiFi.reconnect();continue;
    }
    cJSON* doc=nullptr;
    int status=post(code[0]?"poll":"start",next.token,"{}",&doc);
    if(status!=200){
      failures++;lastStatus=status;
      Serial.printf("Link: %s failed with %d, attempt %d\n",code[0]?"poll":"start",status,failures);
      continue;
    }
    failures=0;
    auto flag=cJSON_GetObjectItemCaseSensitive(doc,"linked");
    const char* fresh=cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc,"code"));
    auto open=cJSON_GetObjectItemCaseSensitive(doc,"open");
    if(cJSON_IsTrue(flag))linked=true;
    else if(fresh&&strlen(fresh)==6&&strspn(fresh,"ABCDEFGHJKMNPQRSTUVWXYZ23456789")==6){
      if(strcmp(code,fresh)){snprintf(code,sizeof code,"%s",fresh);present();}
    }else if(code[0]&&cJSON_IsFalse(open))code[0]=0;   // expired: ask for a new one
    cJSON_Delete(doc);
  }
  state.pairing=false;state.busy=false;
  if(linked)return true;
  char why[26]="ERNEUT EINRICHTEN";
  if(failures>=15)snprintf(why,sizeof why,lastStatus==-2?"WLAN GETRENNT":lastStatus<0?"KEINE ANTWORT":"SERVERFEHLER %d",lastStatus);
  show(cancelled?"ABGEBROCHEN":failures>=15?"NICHT GEKOPPELT":"CODE UNGUELTIG",why);
  return false;
}
static void pairDevice(){
  state.update=0;state.busy=true;show("WLAN STARTET");radioOff();state.busy=false;
  Login next=login;
  bool ready=portal(next);radioOff();
  if(!ready)return;
  if(login.token[0]){
    state.confirm=true;
    show("BESTAETIGEN","WLAN WECHSELN","HANDY PRUEFEN");
    Action a=None;
    for(int i=0;i<600&&a==None;i++){delay(100);a=receive();}
    state.confirm=false;
    if(a!=Confirm){show("ABGEBROCHEN");return;}
  }
  state.busy=true;show("VERBINDE");
  bool ok=connect(next);
  const bool connected=ok;
  if(ok&&!login.token[0])ok=linkAccount(next);
  if(ok&&prefs.putBytes("login",&next,sizeof next)==sizeof next){
    login=next;state.busy=false;show("GEKOPPELT");return;
  }
  if(!connected||login.token[0]){
    radioOff();state.busy=false;
    show(!connected?"WLAN PRUEFEN":"NICHT GEKOPPELT",!connected?"2.4 GHZ NUTZEN":"ERNEUT VERSUCHEN");
  }else radioOff();
}
static uint16_t rgb565(const char* hex){
  uint32_t v=strtoul(hex,nullptr,16);
  return ((v>>8)&0xf800)|((v>>5)&0x7e0)|((v>>3)&31);
}
static void syncDevice(const Snapshot& s,int approved){
  char buf[240];
  snprintf(buf,sizeof buf,"{\"build\":%d,\"mood\":%d,\"bond\":%d,\"energy\":%d,\"curiosity\":%d,\"rev\":%d,\"iris\":%d,\"pupil\":%d}",
    STARHEART_BUILD,s.mood,s.bond,s.energy,s.curiosity,s.rev,s.iris,s.pupil);
  cJSON* doc=nullptr;
  int status=post("sync",login.token,buf,&doc);
  if(status==401){clearLogin();return;}
  if(status!=200){state.update=0;show("SYNC FEHLER","NEUER VERSUCH FOLGT");return;}
  auto number=[&](const char* key){
    auto node=cJSON_GetObjectItemCaseSensitive(doc,key);
    return cJSON_IsNumber(node)?node->valueint:0;
  };
  auto str=[&](const char* key){return cJSON_GetStringValue(cJSON_GetObjectItemCaseSensitive(doc,key));};
  int rev=number("rev"),v=number("version");
  if(const char* who=str("name")){
    int n=0;
    for(;*who&&n<24;who++)if(isalnum((unsigned char)*who))account[n++]=toupper((unsigned char)*who);
    account[n]=0;
  }
  if(rev>s.rev&&valid(str("iris"),6)&&valid(str("pupil"),6)){
    Look l{rev,rgb565(str("iris")),rgb565(str("pupil")),true};
    xQueueOverwrite(looks,&l);
  }
  state.update=v>STARHEART_BUILD?v:0;
  if(approved&&approved==state.update){
    state.busy=true;show("UPDATE LAEUFT","AM KABEL LASSEN");
    if(install(v,number("size"),str("sha")))ESP.restart();
    state.busy=false;show("UPDATE FEHLER","ERNEUT VERSUCHEN");
  }else show("ONLINE",state.update?"UPDATE BEREIT":account[0]?account:"STAR.NEVIP.DEV","VERSION " STRINGIFY(STARHEART_BUILD));
  cJSON_Delete(doc);
}
static void worker(void*){
  WiFi.persistent(false);
  if(prefs.getBytesLength("login")==sizeof login)prefs.getBytes("login",&login,sizeof login);
  show(login.token[0]?"VERBINDE":"UNGEKOPPELT","STAR.NEVIP.DEV");
  uint32_t due=millis();Snapshot s{};
  for(;;){
    delay(100);
    int approved=0;auto a=receive(&approved);
    if(a==Setup){pairDevice();due=millis()+1000;continue;}
    if(a==Forget&&login.token[0]){
      state.busy=true;show("TRENNEN");
      if(WiFi.status()==WL_CONNECTED)post("forget",login.token,"{}");
      clearLogin();show("WLAN GELOESCHT","KONTO PRUEFEN");continue;
    }
    if(!login.token[0]||!xQueuePeek(stats,&s,0))continue;
    if(s.pocket){if(WiFi.getMode()!=WIFI_OFF){radioOff();show("PAUSE");}due=millis();continue;}
    if(a!=Install&&a!=SyncNow&&int32_t(millis()-due)<0)continue;
    if(a==SyncNow){state.busy=true;show("ABGLEICH","STAR.NEVIP.DEV");}
    if(WiFi.status()==WL_CONNECTED||connect(login))syncDevice(s,a==Install?approved:0);
    else {state.update=0;show("OFFLINE","NEUER VERSUCH FOLGT");radioOff();}
    if(state.busy&&a==SyncNow){state.busy=false;xQueueOverwrite(views,&state);}
    if(s.save)radioOff();
    due=millis()+(s.save?300000:30000);
  }
}
void begin(){
  if(!prefs.begin("starcloud",false))return;
  if(prefs.getBytesLength("look")==sizeof active)prefs.getBytes("look",&active,sizeof active);
  views=xQueueCreate(1,sizeof(Screen));stats=xQueueCreate(1,sizeof(Snapshot));
  commands=xQueueCreate(3,sizeof(Command));looks=xQueueCreate(1,sizeof(Look));
  if(!views||!stats||!commands||!looks||xTaskCreatePinnedToCore(worker,"starcloud",16384,nullptr,1,nullptr,0)!=pdPASS){
    commands=nullptr;if(views)show("WLAN FEHLT");
  }
}
void colors(uint16_t& iris,uint16_t& pupil){
  if(active.enabled){iris=active.iris;pupil=active.pupil;}
}
void localColor(){
  if(active.enabled){active.enabled=false;prefs.putBytes("look",&active,sizeof active);}
}
static int percent(float f){return int(constrain(f,0.f,1.f)*100+.5f);}
bool tick(int mood,float bond,float energy,float curiosity,uint16_t iris,uint16_t pupil,bool pocket,bool save){
  if(!commands)return false;
  Look l;
  if(xQueueReceive(looks,&l,0)){
    if(prefs.putBytes("look",&l,sizeof l)==sizeof l){active=l;return true;}
  }
  Snapshot s{mood,percent(bond),percent(energy),percent(curiosity),active.rev,iris,pupil,pocket,save};
  xQueueOverwrite(stats,&s);return false;
}
}
