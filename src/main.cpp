#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include <time.h>
#include "root_ca.h"
#include "web_ui.h"

// ideaspark ESP32 1.9 inch: ST7789, 170 x 320 portrait.
Adafruit_ST7789 lcd(15, 2, 4);
// Draw directly: a full 108800-byte canvas may fail to allocate on this ESP32.
Adafruit_ST7789 &canvas=lcd;
WebServer server(80);
WiFiManager wifi;
Preferences prefs;
String city, lastError, dataTime;
double latitude=0, longitude=0;
float temperature=0, humidity=0, wind=0, pressure=0;
int code=0;
bool hasCity=false, hasWeather=false, requestWeather=false, requestWifi=false;
bool isDay=false, lightTheme=false;
uint32_t lastAttempt=0, lastSuccess=0, lastDraw=0;
constexpr uint32_t PERIOD=600000, RETRY=60000;

String description(int c){
  if(c==0)return "Sereno"; if(c<=2)return "Parzialmente nuvoloso"; if(c==3)return "Nuvoloso";
  if(c==45||c==48)return "Nebbia"; if(c>=51&&c<=57)return "Pioviggine";
  if(c>=61&&c<=67)return "Pioggia"; if(c>=71&&c<=77)return "Neve";
  if(c>=80&&c<=82)return "Rovesci"; if(c==85||c==86)return "Rovesci di neve";
  if(c>=95)return "Temporale"; return "Meteo variabile";
}
void text(int x,int y,const String &s,int size=1,uint16_t color=0xBFFF){
  canvas.setCursor(x,y);canvas.setTextSize(size);canvas.setTextColor(color);canvas.print(s);
}
// Built-in font is ASCII; web UI retains full Unicode city names.
String displayName(String s){String out;for(size_t i=0;i<s.length()&&out.length()<27;i++){uint8_t c=s[i];if(c>=32&&c<127)out+=(char)c;else if((c&0xC0)!=0x80)out+='?';}return out;}
uint16_t rgb(int r,int g,int b){return lcd.color565(r,g,b);}
const char *weatherScene(int c){
  if(c==0)return "clear";
  if(c<=2)return "partly";
  if(c==3)return "cloudy";
  if(c==45||c==48)return "fog";
  if((c>=71&&c<=77)||c==85||c==86)return "snow";
  if(c>=95)return "storm";
  if((c>=51&&c<=67)||(c>=80&&c<=82))return "rain";
  return "cloudy";
}
void backgroundCloud(int x,int y,int radius,uint16_t color){
  lcd.fillCircle(x,y,radius,color);lcd.fillCircle(x+radius,y-6,radius+4,color);
  lcd.fillCircle(x+radius*2,y+2,radius-2,color);lcd.fillRoundRect(x-radius,y,radius*4,radius,8,color);
}
void spaceBackground(){
  String scene=hasWeather?weatherScene(code):"clear";
  bool cloudy=scene!="clear",wet=scene=="rain"||scene=="storm";
  for(int y=0;y<170;y++){
    float t=y/169.0f;
    uint16_t color;
    if(lightTheme){
      if(scene=="clear"||scene=="partly")color=rgb(72+130*t,177+65*t,255);
      else if(scene=="snow")color=rgb(178+53*t,208+33*t,236+17*t);
      else color=rgb(137+69*t,163+59*t,189+45*t);
    }else color=rgb(7+10*t,10+12*t,31+24*t);
    lcd.drawFastHLine(0,y,320,color);
  }
  if(!lightTheme&&(!hasWeather||code<=2)){
    for(int i=0;i<75;i++){int x=(i*73+19)%320,y=(i*47+7)%170;lcd.drawPixel(x,y,i%3?rgb(84,101,168):0xFFFF);}
  }
  if(lightTheme&&(scene=="clear"||scene=="partly")){
    for(int i=0;i<10;i++){float a=i*PI/5;lcd.drawLine(271+cosf(a)*34,60+sinf(a)*34,271+cosf(a)*58,60+sinf(a)*58,rgb(222,239,188));}
  }
  if(cloudy){
    uint16_t cloud=lightTheme?rgb(210,223,234):rgb(28,38,66);
    backgroundCloud(20,54,24,cloud);backgroundCloud(202,22,29,cloud);
    if(scene!="partly")backgroundCloud(106,39,25,lightTheme?rgb(228,236,242):rgb(38,49,76));
  }
  if(wet){for(int i=0;i<24;i++){int x=(i*47+18)%320,y=45+(i*29)%65;lcd.drawLine(x,y,x-4,y+9,lightTheme?rgb(102,143,184):rgb(54,85,134));}}
  if(scene=="snow"){for(int i=0;i<35;i++)lcd.fillCircle((i*59+8)%320,37+(i*31)%78,1,0xFFFF);}
  if(scene=="fog"){
    for(int y=49;y<114;y+=14)lcd.drawFastHLine(0,y,320,lightTheme?rgb(223,231,236):rgb(44,55,77));
  }
}
void weatherIcon(int x,int y,int c){
  if(c<=2){
    if(hasWeather&&!isDay){lcd.fillCircle(x,y,21,rgb(214,231,255));lcd.fillCircle(x-6,y-7,4,rgb(157,186,225));lcd.fillCircle(x+8,y+5,5,rgb(170,198,235));}
    else {
      for(int i=0;i<12;i++){float a=i*PI/6;lcd.drawLine(x+cosf(a)*24,y+sinf(a)*24,x+cosf(a)*30,y+sinf(a)*30,0xFD80);}
      lcd.fillCircle(x,y,20,0xFC40);lcd.fillCircle(x-2,y-2,16,0xFE80);lcd.fillCircle(x-4,y-4,10,0xFFE9);
    }
    if(c==0)return;
  }
  uint16_t cloud=lightTheme?rgb(245,250,255):rgb(164,189,224);
  lcd.fillCircle(x-16,y+7,13,cloud);lcd.fillCircle(x+2,y,18,cloud);lcd.fillCircle(x+21,y+9,12,cloud);
  lcd.fillRoundRect(x-23,y+8,49,15,7,cloud);
  lcd.drawFastHLine(x-14,y+23,34,0x5DFF);
  if(c>=95){lcd.fillTriangle(x+1,y+18,x-10,y+38,x+3,y+35,0xFFE0);lcd.fillTriangle(x+3,y+30,x-1,y+48,x+14,y+27,0xFFE0);}
  else if(c>=51){for(int i=0;i<3;i++){int dx=x-17+i*18;if(c>=71&&c<=77||c==85||c==86){lcd.drawLine(dx-3,y+34,dx+3,y+40,0xFFFF);lcd.drawLine(dx+3,y+34,dx-3,y+40,0xFFFF);}else{lcd.drawLine(dx+3,y+31,dx-1,y+40,0x07FF);lcd.drawLine(dx+4,y+31,dx,y+40,0x07FF);}}}
  else if(c==45||c==48){lcd.drawFastHLine(x-26,y+32,48,0x7DFF);lcd.drawFastHLine(x-16,y+38,45,0xAD7F);}
}
void metric(int x,const String &label,const String &value,uint16_t accent){
  lcd.fillRoundRect(x,119,98,31,6,lightTheme?rgb(241,249,255):rgb(13,25,53));
  lcd.drawRoundRect(x,119,98,31,6,lightTheme?rgb(157,185,208):rgb(48,57,104));
  lcd.fillRoundRect(x+1,125,3,18,1,accent);
  text(x+9,123,label,1,accent);text(x+9,136,value,1,lightTheme?rgb(15,35,62):0xFFFF);
}
void draw(const String &message=""){
  static String previous;
  String state=message+"|"+city+"|"+dataTime+"|"+lastError+"|"+String(hasWeather)+"|"+String(isDay)+"|"+String(code)+"|"+String(temperature,1)+"|"+String(humidity,0)+"|"+String(wind,0)+"|"+String(pressure,0)+"|"+String(WiFi.status())+"|"+WiFi.localIP().toString()+"|"+String(hasWeather&&millis()-lastSuccess>PERIOD*2);
  if(state==previous)return;
  previous=state;
  lightTheme=hasWeather&&isDay&&message.isEmpty();
  uint16_t ink=lightTheme?rgb(14,38,66):0xFFFF;
  uint16_t blue=lightTheme?rgb(0,81,138):0x7DFF;
  spaceBackground();
  lcd.fillRoundRect(7,6,63,15,4,0x4814);text(20,10,"ORBITA",1,0xF9BF);
  text(80,10,hasWeather?(isDay?"METEO / GIORNO":"METEO / NOTTE"):"WEATHER STATION",1,blue);
  lcd.fillCircle(301,13,3,WiFi.status()==WL_CONNECTED?0x07F0:0xFD60);
  lcd.drawFastHLine(9,26,302,lightTheme?rgb(109,158,195):0x5A5F);
  if(message.length()){
    lcd.fillRoundRect(8,34,304,116,10,rgb(14,22,57));lcd.drawRoundRect(8,34,304,116,10,0x735F);
    text(18,44,message,1,0x07FF);text(18,69,"Rete: Orbita-Setup",2,0xFFFF);
    text(18,96,"Password: MeteoSetup32",1,0xFEA0);text(18,124,"Apri http://192.168.4.1",1,0x07FF);
  }
  else {
    text(11,34,hasCity?displayName(city):"Scegli la citta dal web",1,ink);
    lcd.setFont(&FreeSansBold24pt7b);lcd.setTextSize(1);lcd.setTextColor(ink);lcd.setCursor(9,93);lcd.print(hasWeather?String(temperature,1):"--.-");lcd.setFont();
    text(166,60,"o",1,blue);text(178,65,"C",2,blue);
    weatherIcon(266,69,hasWeather?code:2);
    text(11,104,hasWeather?description(code):"In attesa dei dati online",1,lightTheme?rgb(58,67,86):0xFEA0);
    metric(8,"UMIDITA",hasWeather?String(humidity,0)+" %":"-- %",lightTheme?rgb(0,104,158):0x07FF);
    metric(111,"VENTO",hasWeather?String(wind,0)+" km/h":"-- km/h",lightTheme?rgb(137,43,153):0xF9BF);
    metric(214,"PRESSIONE",hasWeather?String(pressure,0)+" hPa":"-- hPa",lightTheme?rgb(143,84,0):0xFEA0);
  }
  text(9,158,WiFi.status()==WL_CONNECTED?"WEB "+WiFi.localIP().toString():"Wi-Fi non connesso",1,blue);
  bool stale=hasWeather&&(WiFi.status()!=WL_CONNECTED||lastError.length()||millis()-lastSuccess>PERIOD*2);
  text(205,158,stale?"DATI VECCHI":lastError.length()?"ERRORE API":hasWeather?dataTime.substring(11,16)+" METEO":"SETUP",1,stale||lastError.length()?(lightTheme?rgb(159,57,0):0xFD60):(lightTheme?rgb(0,93,65):0x07F0));
}
String encode(const String &s){String r;const char *hex="0123456789ABCDEF";for(size_t i=0;i<s.length();i++){uint8_t c=s[i];if(isalnum(c)||c=='-'||c=='_'||c=='.')r+=(char)c;else{r+='%';r+=hex[c>>4];r+=hex[c&15];}}return r;}
bool getJson(const String &url,JsonDocument &doc){
  if(WiFi.status()!=WL_CONNECTED){lastError="Wi-Fi scollegato";return false;}
  if(time(nullptr)<1700000000){lastError="Sincronizzazione ora in corso";return false;}
  WiFiClientSecure client;client.setCACert(ROOT_CA);client.setHandshakeTimeout(10);
  HTTPClient http;http.setConnectTimeout(6000);http.setTimeout(8000);http.useHTTP10(true);
  if(!http.begin(client,url)){lastError="Avvio HTTPS non riuscito";return false;}
  int status=http.GET();if(status!=200){lastError="Servizio meteo non raggiungibile ("+String(status)+")";http.end();return false;}
  auto err=deserializeJson(doc,http.getStream());http.end();if(err){lastError="Risposta meteo non valida";return false;}return true;
}
void fetchWeather(){
  lastAttempt=millis();requestWeather=false;JsonDocument doc;
  String url="https://api.open-meteo.com/v1/forecast?latitude="+String(latitude,5)+"&longitude="+String(longitude,5)+"&current=temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,pressure_msl,is_day&timezone=auto&forecast_days=1";
  if(!getJson(url,doc))return;
  JsonObject c=doc["current"];
  for(const char *key:{"temperature_2m","relative_humidity_2m","weather_code","wind_speed_10m","pressure_msl"})if(!c[key].is<float>()&&!c[key].is<int>()){lastError="Dati meteo incompleti";return;}
  if(!c["time"].is<const char*>()){lastError="Ora meteo mancante";return;}
  if(!c["is_day"].is<int>()||(c["is_day"].as<int>()!=0&&c["is_day"].as<int>()!=1)){lastError="Dati giorno/notte mancanti";return;}
  isDay=c["is_day"].as<int>()==1;
  temperature=c["temperature_2m"];humidity=c["relative_humidity_2m"];wind=c["wind_speed_10m"];pressure=c["pressure_msl"];code=c["weather_code"];dataTime=c["time"].as<String>();
  hasWeather=true;lastSuccess=millis();lastError="";
}
void sendJson(int status,JsonDocument &doc){String body;serializeJson(doc,body);server.sendHeader("Cache-Control","no-store");server.send(status,"application/json; charset=utf-8",body);}
void error(int status,const String &s){JsonDocument d;d["error"]=s;sendJson(status,d);}
void portal(){
  draw("CONFIGURAZIONE WI-FI");server.stop();
  wifi.setConfigPortalTimeout(180);wifi.startConfigPortal("Orbita-Setup","MeteoSetup32");
  server.begin();requestWeather=hasCity;draw();
}
void setup(){
  Serial.begin(115200);pinMode(0,INPUT_PULLUP);pinMode(32,OUTPUT);digitalWrite(32,HIGH);
  SPI.begin(18,-1,23,15);lcd.init(170,320);lcd.setRotation(1);canvas.setTextWrap(false);
  prefs.begin("orbita",false);city=prefs.getString("city","");latitude=prefs.getDouble("lat",0);longitude=prefs.getDouble("lon",0);hasCity=city.length()>0;
  draw("AVVIO / WI-FI");WiFi.mode(WIFI_STA);WiFi.setAutoReconnect(true);
  wifi.setConfigPortalTimeout(180);wifi.setConnectTimeout(20);
  if(!wifi.autoConnect("Orbita-Setup","MeteoSetup32")){delay(1000);ESP.restart();}
  configTime(0,0,"pool.ntp.org","time.nist.gov");
  server.on("/",HTTP_GET,[]{server.send_P(200,"text/html; charset=utf-8",WEB_UI);});
  server.on("/api/status",HTTP_GET,[]{JsonDocument d;d["city"]=city;d["connected"]=WiFi.status()==WL_CONNECTED;d["ssid"]=WiFi.SSID();d["ip"]=WiFi.localIP().toString();d["error"]=lastError;d["stale"]=WiFi.status()!=WL_CONNECTED||lastError.length()>0||millis()-lastSuccess>PERIOD*2;if(hasWeather){auto w=d["weather"].to<JsonObject>();w["temperature"]=temperature;w["humidity"]=humidity;w["wind"]=wind;w["pressure"]=pressure;w["description"]=description(code);w["is_day"]=isDay;w["code"]=code;w["scene"]=weatherScene(code);w["time"]=dataTime;}sendJson(200,d);});
  server.on("/api/search",HTTP_GET,[]{String q=server.arg("q");q.trim();if(q.length()<2||q.length()>80){error(400,"Inserisci da 2 a 80 caratteri");return;}JsonDocument d;if(!getJson("https://geocoding-api.open-meteo.com/v1/search?count=5&language=it&name="+encode(q),d)){error(502,lastError);return;}sendJson(200,d);});
  server.on("/api/city",HTTP_POST,[]{
    String name=server.arg("name"),a=server.arg("lat"),b=server.arg("lon");char *endA,*endB;
    double lat=strtod(a.c_str(),&endA),lon=strtod(b.c_str(),&endB);name.trim();
    if(name.isEmpty()||name.length()>200||a.isEmpty()||b.isEmpty()||*endA||*endB||!isfinite(lat)||!isfinite(lon)||lat< -90||lat>90||lon< -180||lon>180){error(400,"Localita non valida");return;}
    city=name;latitude=lat;longitude=lon;hasCity=true;hasWeather=false;lastError="";prefs.putString("city",city);prefs.putDouble("lat",latitude);prefs.putDouble("lon",longitude);requestWeather=true;JsonDocument d;d["ok"]=true;sendJson(200,d);
  });
  server.on("/api/wifi",HTTP_POST,[]{JsonDocument d;d["ok"]=true;sendJson(200,d);requestWifi=true;});
  server.onNotFound([]{error(404,"Pagina non trovata");});server.begin();requestWeather=hasCity;draw();
  Serial.println("Web: http://"+WiFi.localIP().toString());
}
void loop(){
  server.handleClient();
  static uint32_t pressedAt=0;static bool held=false;
  if(digitalRead(0)==LOW){if(!held){pressedAt=millis();held=true;}if(millis()-pressedAt>3000){requestWifi=true;held=false;}}else held=false;
  if(requestWifi){requestWifi=false;delay(300);portal();}
  if(hasCity&&WiFi.status()==WL_CONNECTED&&(requestWeather||millis()-lastAttempt>=(lastError.length()?RETRY:PERIOD)))fetchWeather();
  if(millis()-lastDraw>2000){lastDraw=millis();draw();}delay(5);
}
