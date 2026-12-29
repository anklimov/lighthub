/* Copyright © 2017-2018 Andrey Klimov. All rights reserved.
 *
Licensed under the Apache License, Version 2.0 (the "License");
you may not use this file except in compliance with the License.
You may obtain a copy of the License at

    http://www.apache.org/licenses/LICENSE-2.0

Unless required by applicable law or agreed to in writing, software
distributed under the License is distributed on an "AS IS" BASIS,
WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
See the License for the specific language governing permissions and
limitations under the License.

Homepage: http://lazyhome.ru
GIT:      https://github.com/anklimov/lighthub
e-mail    anklimov@gmail.com
*/

#include "main.h"
#include "statusled.h"

#include "flashstream.h"
#include "config.h"
#include "provisioning.h"
#include "controllerinfo.h"
#include "lightspot_app.h"
#if defined(__SAM3X8E__) || defined(ARDUINO_ARCH_STM32)
#include "chipidentity.h"
#endif

#if defined(TIMER_INT)
#include "TimerInterrupt_Generic.h"
#endif

#ifdef CRYPT
#include "RNG.h"
#endif

#ifdef SYSLOG_ENABLE
#include <Syslog.h>

    #ifndef WIFI_ENABLE
    EthernetUDP udpSyslogClient;
    #else
    WiFiUDP udpSyslogClient;
    #endif
Syslog udpSyslog(udpSyslogClient, SYSLOG_PROTO_BSD);
static char syslogDeviceHostname[16];

    #if defined(debugSerialPort) && !defined(NOSERIAL)
    Streamlog debugSerial(&debugSerialPort,LOG_DEBUG,&udpSyslog); 
    Streamlog errorSerial(&debugSerialPort,LOG_ERROR,&udpSyslog,ledRED);
    Streamlog infoSerial (&debugSerialPort,LOG_INFO,&udpSyslog);
    #else
    Streamlog debugSerial(NULL,LOG_DEBUG,&udpSyslog);
    Streamlog errorSerial(NULL,LOG_ERROR,&udpSyslog,ledRED);
    Streamlog infoSerial (NULL,LOG_INFO,&udpSyslog);
    #endif

#else
     #if defined(debugSerialPort) && !defined(NOSERIAL)
        Streamlog debugSerial(&debugSerialPort,LOG_DEBUG);
        Streamlog errorSerial(&debugSerialPort,LOG_ERROR, ledRED);
        Streamlog infoSerial (&debugSerialPort,LOG_INFO);
     #else
        Streamlog debugSerial(NULL,LOG_DEBUG);
        Streamlog errorSerial(NULL,LOG_ERROR, ledRED);
        Streamlog infoSerial (NULL,LOG_INFO);
     #endif   
#endif

flashStream sysConfStream;
systemConfig sysConf(&sysConfStream);


#ifdef CANDRV
canDriver LHCAN;
canStream CANConfStream(&LHCAN); 
#endif

extern long  timer0_overflow_count;	 
#ifdef WIFI_ENABLE
WiFiClient ethClient;

    #if not defined(WIFI_MANAGER_DISABLE)
        WiFiManager wifiManager;
    #endif

#else
#if not defined (NOIP)
#include <Dhcp.h>
EthernetClient ethClient;
#endif //NOIP
#endif

#if defined(OTA_ENABLE)
#include <ArduinoOTA.h>
#endif

#ifdef MDNS_ENABLE
    #ifndef WIFI_ENABLE
    EthernetUDP mdnsUDP;
    MDNS mdns(mdnsUDP);
    #endif
#endif

StatusLED statusLED(ledRED);

lan_status lanStatus = INITIAL_STATE;

const char verval_P[] PROGMEM = QUOTE(PIO_SRC_REV);

#ifdef CRYPT
char cryptoKey[] = QUOTE(SHAREDSECRET);
#endif

#if defined(__SAM3X8E__) || defined(ARDUINO_ARCH_STM32)
UID UniqueID;
#endif
uint8_t brokers = 0;
char *deviceName = NULL;
 aJsonObject *topics = NULL;
 aJsonObject *root = NULL;
 aJsonObject *items = NULL;
 aJsonObject *inputs = NULL;
 aJsonObject *brokersArr = NULL;
 aJsonObject *mqttArr = NULL;
#ifdef _modbus
 aJsonObject *modbusObj = NULL;
#endif
#ifdef _owire
 aJsonObject *owArr = NULL;
#endif
#ifdef _dmxout
 aJsonObject *dmxArr = NULL;
#endif

#ifdef SYSLOG_ENABLE
volatile bool syslogInitialized = false;
static uint32_t syslogRetry = 0;

static void stopSyslog() {
    syslogRetry = 0;
    if (syslogInitialized) {
        syslogInitialized = false;
        udpSyslogClient.stop();
    }
    resetSyslogBuffer();
}
#endif

#ifdef WIFI_ENABLE
volatile uint32_t WiFiAwaitingTime =0;
#endif

volatile uint32_t timerPollingCheck = 0;
volatile uint32_t timerInputCheck = 0;
volatile uint32_t timerLanCheckTime = 0;
volatile uint32_t timerThermostatCheck = 0;
volatile uint32_t timerSensorCheck =0;
volatile unsigned long timerCount=0; 
volatile int16_t  timerNumber=-1;
volatile int8_t   timerHandlerBusy=0;
volatile uint32_t cryptoSalt=0;
volatile uint32_t ultrasonicInputCheck=0;
//uint32_t timerCtr=0;

aJsonObject *pollingItem = NULL;

volatile bool owReady = false;
volatile bool configOk = false; // At least once connected to MQTT
volatile bool configLoaded = false;
volatile bool initializedListeners = false;
volatile uint8_t DHCP_failures = 0;
volatile int8_t ethernetIdleCount =0;
volatile int8_t configLocked = 0;

static bool infoPending = false;

#if defined (_modbus)
ModbusMaster node;
#endif

#if not defined (NOIP)   
PubSubClient mqttClient(ethClient);
#endif

bool wifiInitialized;

int8_t mqttErrorRate=0;

#if defined(__SAM3X8E__)
void watchdogSetup(void) {}    //Do not remove - strong re-definition WDT Init for DUE
#endif

bool cleanConf(short locksAlowed )
{
  if (!root) 
    {
    //debugSerial<<F("No root")<<endl;    
    return true;
    }

if (configLocked>locksAlowed)
                {
                    errorSerial<<F("Can not clean - locked")<<endl;
                    return false;
                }
debugSerial<<F("Stopping channels ...")<<endl;
timerHandlerBusy++;
inputStop();
//Stoping the channels
if (items)
{
aJsonObject * item = items->child;
    while (item)
    {
            if (item->type == aJson_Array && (aJson.getArraySize(item)>0))
            {  
                Item it(item->name);
                if (it.isValid()) it.Stop();
                yield();

            }
        item = item->next;
    } 
} else debugSerial<<F("nothing to stop")<<endl;
pollingItem = NULL;
debugSerial<<F("Stopped")<<endl;
delay(100);
#ifdef SYSLOG_ENABLE
stopSyslog();
#endif
configLoaded=false;
#ifdef CANDRV
    LHCAN.clearConfig();
#endif
sysConf.setETAG("");
debugSerial<<F("Deleting conf. RAM was:")<<freeRam();
    aJson.deleteItem(root);
    root   = NULL;
    inputs = NULL;
    items  = NULL;
    topics = NULL;
    brokersArr = NULL;
    mqttArr = NULL;
    deviceName = NULL;
    brokers = 0;

  #ifdef _dmxout
  dmxArr = NULL;
  #endif
  #ifdef _owire
  owArr = NULL;
  #endif
  #ifdef _modbus
  modbusObj = NULL;
  #endif
     debugSerial<<F(" is ")<<freeRam()<<endl;
     
     configOk=false;
 timerHandlerBusy--;     
 return true;
}

bool isNotRetainingStatus() {
  return (lanStatus != RETAINING_COLLECTING);
}

#if defined(CANDRV) && defined(OTA_ENABLE) && !defined(NOIP)
#include "canhttp.h"
#endif

// Custom HTTP request handler
// Return values: 
// 1 - work completed. Dont need to respond, just close socket
// 0 - no match continue with default lib behavior
// 401 - not authorized
// 400 - bad request
// 200 | CONTENT_TYPE - ok + content_type
//  ... same sor other http codes
// if response != "" - put response in http answer

uint16_t httpHandler(Client& client, String request, uint8_t method, long contentLength, bool authorized, String& response )
{
  #ifdef OTA_ENABLE  
    //String response = "";
    debugSerial<<method<<F(" ")<<request<<endl;
#if defined(CANDRV) && !defined(NOIP)
    if (method != HTTP_OPTIONS && request.startsWith(F("/api/v1/can/"))) {
        if (!authorized) return 401;
        return can_http::request(client, request.c_str() + sizeof("/api/v1/can/") - 1, method, contentLength);
    }
#endif
    if (method == HTTP_GET && request == F("/api/v1/info")) {
        if (!authorized) return 401;
        ArduinoOTA.sendHttpResponse(client, 200 | HTTP_TEXT_JSON, false);
        client.println(F("Cache-Control: no-store\r\n"));
        writeControllerInfo(client);
        return 1;
    }
    if (method != HTTP_OPTIONS && (request == F("/config.json") ||
                                   request.startsWith(F("/config.json?")))) {
        if (!authorized) return 401;
        if (method == HTTP_POST) {
            infoPending = true;
            return sysConf.pushConfig(client, contentLength);
        }
        // Only GET may reach ArduinoOTA: it opens PUT in truncate mode.
        return method == HTTP_GET ? 0 : 400;
    }
    if (method != HTTP_OPTIONS && (request == F("/config.bin") ||
                                   request.startsWith(F("/config.bin?"))) && !authorized)
        return 401;
    if (method == HTTP_GET && request == (F("/"))) 
        {
          
         ArduinoOTA.sendHttpResponse(client,301,false);  // Send only HTTP header, no close socket 
         client.println(
#ifdef REDIRECTION_URL
//Redirect to cloud PWA application               
             String(F("Location: http://")) + F(QUOTE(REDIRECTION_URL))
#else
             String(F("Location: /index.html"))
#endif   

             +String(F("?mac="))+sysConf.getMACString()
             +String(F("&ip="))+ toString( Ethernet.localIP())
             +String(F("&port="))+ OTA_PORT 
             +String(F("&name="))+deviceName
             );

         client.println();
         delay(100);
         client.stop();
         return 1;
        }
    

    if (method == HTTP_POST && request.startsWith(F("/item/")))
       {
        if (!authorized) return 401;   
        request.remove(0,6);      
        String body=client.readStringUntil('\n');
        Item   item((char*)request.c_str());
          if (!item.isValid() || !item.Ctrl((char*) body.c_str())) return 400;

        itemCmd ic;
        ic.loadItem(&item,FLAG_COMMAND|FLAG_PARAMETERS);
        char buf[32];
        response=ic.toString(buf, sizeof(buf));    
        return 200 | HTTP_TEXT_PLAIN;         
       }
    else if (method == HTTP_GET && request.startsWith(F("/item/")))
       {
        if (!authorized) return 401;   
        request.remove(0,6);
        Item   item((char*)request.c_str());
          if (!item.isValid()) return 400; 

         if (item.itemType == CH_GROUP)
           {if (item.isActive()) item.setCmd(CMD_ON); else item.setCmd(CMD_OFF);} 

         itemCmd ic;
         ic.loadItem(&item,FLAG_COMMAND|FLAG_PARAMETERS);

         char buf[32];
         response=ic.toString(buf, sizeof(buf));
         return 200 | HTTP_TEXT_PLAIN;  
        
       }  
    else if (method == HTTP_GET && request.startsWith(F("/ram/")))
    {
    if (!authorized) return 401;  
    aJsonObject * dumpObject; 
    request.remove(0,5);
    
    if (request == "." && items)  dumpObject = items;
    else if (request != "" && items)
        {
         dumpObject =  aJson.getObjectItem(items, request.c_str());
         if (!dumpObject) return 404;
        }
    else dumpObject = root;

    ArduinoOTA.sendHttpResponse(client,200 | HTTP_TEXT_JSON,false);  // Send only HTTP header, no close socket 
    client.println();
   // char* outBuf = (char*) malloc(MAX_JSON_CONF_SIZE); /* XXX: Dynamic size. */
   // if (outBuf == NULL) return 500;
    aJsonStream socketStream = aJsonStream(&client);
  //aJsonStringStream stringStream(NULL, outBuf, MAX_JSON_CONF_SIZE);
    aJson.print(dumpObject, &socketStream);
    delay(100);
    client.stop();
    return 1;
  
  //size_t res = sysConfStream.write((byte*) outBuf,len);
  //free (outBuf);

    }

    else if (method == HTTP_POST && request.startsWith(F("/command/"))) 
        {
        int result = 400;    
        if (!authorized) return 401;    
        request.remove(0,9);
        if (request == F("get")) {
            // Read only the declared argument; no newline or timeout required.
            char address[MAXFLASHSTR + 2];
            if (contentLength >= (long)sizeof(address)) return 400;
            size_t n = contentLength > 0 ? (size_t)contentLength : 0;
            if (n && (client.readBytes(address, n) != n || memchr(address, 0, n))) return 400;
            if (n && address[n-1] == '\n') --n;
            if (n && address[n-1] == '\r') --n;
            address[n] = 0;
            char *args[] = {nullptr, address};
            return cmdFunctionGet(n ? 2 : 1, args);
        }
        String body = contentLength == 0 ? String() : client.readStringUntil('\n');
        if (body.endsWith(F("\r"))) body.remove(body.length()-1);
        
        request+=" ";
        request+=body;

        if (request.equalsIgnoreCase(F("reboot "))) ArduinoOTA.sendHttpResponse(client,200);  
        const char* res=request.c_str();
        result =  cmd_parse((char*) res);   
        if (! result) return 404;
        return result;      
        } 
#endif     
    return 0;  //Unknown
}

int inTopic (char * topic,  topicType tt)
{
char buf[MQTT_TOPIC_LENGTH + 1];
int pfxlen;
int intopic;
  setTopic(buf,sizeof(buf)-1,tt);
  pfxlen = strlen(buf);
  intopic = strncmp(topic, buf, pfxlen);
  // debugSerial<<buf<<" "<<pfxlen<<" "<<intopic<<endl;
  if (!intopic) return pfxlen;
  return 0; 
}    

#if not defined (NOIP)
void mqttCallback(char *topic, byte *payload, unsigned int length) 
{
    // The device subscribes to its own prefix. Ignore metadata echoes.
    const char *suffix = strrchr(topic, '/');
    if (suffix && (!strcmp_P(suffix + 1, info_P) || !strcmp_P(suffix + 1, ip_P))) return;
#ifdef CANDRV
    if (suffix && !strcmp_P(suffix + 1, canEvents_P)) return;
#endif
    if (!payload || !length) {debugSerial<<F("\n")<<F("Empty: [")<<topic<<F("]")<<endl;return;}
    payload[length] = 0;

    int fr = freeRam();

    debugSerial<<F("MQTT:")<<fr<<F(":[")<<topic<<F("] ");

    if (fr < 250+MQTT_TOPIC_LENGTH) {
        errorSerial<<F("OutOfMemory!")<<endl;
        return;// -2;
    }
    
    statusLED.flash(ledBLUE);
    debugSerial<<F("\"")<<(char*)payload<<F("\"")<<endl;
   
    short pfxlen  = 0;
    char * itemName = NULL;
    char savedTopic[MQTT_TOPIC_LENGTH] = "";
    bool forLocal=false;
    bool forBcast=false;
    aJsonObject * remoteConfig = NULL;
    int remoteID=0;

// in Retaining status - trying to restore previous state from retained output topic. Retained input topics are not relevant.
if  (lanStatus == RETAINING_COLLECTING) 
{
        pfxlen=inTopic(topic,T_OUT);
        if (!pfxlen) // There is not status topic
           {
            if (mqttClient.isRetained()) 
                {
                //pfxlen=inTopic(topic,T_BCST);   //Dont delete bcast topics (just skip on restore retaining)
                //if (!pfxlen) pfxlen = inTopic(topic,T_DEV);
                pfxlen = inTopic(topic,T_DEV);   
                if (!pfxlen)  return; // Not command topic
                if (strrchr(topic,'$')) return;
                debugSerial<<F("MQTT: CleanUp retained topic ")<<topic<<endl;
                mqttClient.deleteTopic(topic);
                }
            return;     
           } 
         else forLocal = true;  
 }
else
{
     /*   pfxlen=inTopic(topic,T_DEV);
        if (!pfxlen) pfxlen = inTopic(topic,T_BCST);  
           else // Personal device topic
               strncpy(savedTopic,topic,sizeof(savedTopic)-1);   //Save topic to delete after exec
*/
        pfxlen=inTopic(topic,T_DEV);
        if (pfxlen)
        {
            strncpy(savedTopic,topic,sizeof(savedTopic)-1);   //Save topic to delete after exec
            forLocal=true;  
        }
        else
        {
            pfxlen = inTopic(topic,T_BCST);  
            if (pfxlen) forBcast = true;
        }


       //if (pfxlen) forLocal=true;       
                
        #ifdef CANDRV  
          // else  //Nor local or bcst name, try can names
            if (!forLocal && !forBcast)
            {    
                pfxlen=inTopic(topic,T_ROOT); //check root
                if (pfxlen)
                {
                remoteConfig = LHCAN.findConfbyName(topic+pfxlen,&remoteID);
                if (remoteConfig)
                {
                    while(*(topic+pfxlen) && *(topic+pfxlen)!='/') pfxlen++; //skip controller name
                    if (*(topic+pfxlen)=='/') pfxlen++;
                    debugSerial<<F("MQTT: remote command Item:")<<topic+pfxlen<<endl;
                    strncpy(savedTopic,topic,sizeof(savedTopic)-1); //Save topic to delete after exec
                }
                else pfxlen=0;
                }
            }
        #endif        
}   
    
    if (!pfxlen) {
//        debugSerial<<F("Skipping..")<<endl;
        return;// -3;
    }

    itemName=topic+pfxlen;
    // debugSerial<<itemName<<endl;
    if(!strcmp_P(itemName,CMDTOPIC_P) && payload && (strlen((char*) payload)>1)) {
        mqttClient.deleteTopic(topic);
        if (forLocal || forBcast)  cmd_parse ((char *)payload);
        //TODO implement for remote
        return;// -4;
    }
  //if (itemName[0]=='$') return;// -6; //Skipping homie stuff
  if (strrchr(topic,'$')) return;


/*
  Item item(itemName);    
  if (item.isValid() && (item.Ctrl((char *)payload)>0) && savedTopic[0] && lanStatus != RETAINING_COLLECTING)       

  //if  (lanStatus != RETAINING_COLLECTING && (mqttClient.isRetained())) 
        {
           debugSerial<<F("MQTT: Complete. Remove topic ")<<savedTopic<<endl;
           mqttClient.deleteTopic(savedTopic);   
        }
 */

  bool succeeded = false;

  if (forLocal || forBcast)
  {  
  Item item(itemName);    
    if (item.isValid()) //Local item
    {
          if (item.Ctrl((char *)payload)>0)  succeeded = true;
    }
  }

 #ifdef CANDRV
  if (remoteConfig) 
   {
       aJsonObject * remoteItems = aJson.getObjectItem(remoteConfig,"items");
       if (remoteItems) 
            {
            Item remoteItem(itemName,remoteItems);
            if (remoteItem.Ctrl((char *)payload,NULL,remoteID)>0)   succeeded = true;
            }
   }   
 /// TODO bcast - scan CAN   
 #endif      

if (succeeded && savedTopic[0] && lanStatus != RETAINING_COLLECTING)   
{    
    debugSerial<<F("MQTT: Complete. Remove topic ")<<savedTopic<<endl;
    mqttClient.deleteTopic(savedTopic);   
}
 return;// -7;   
}

#endif //NOIP

void printMACAddress() {
    //macAddress * mac = sysConf.getMAC();
    infoSerial<<F("MAC:");
    for (byte i = 0; i < 6; i++)
{ 
  if (sysConf.mac[i]<16) infoSerial<<"0";
        (i < 5) ?infoSerial<<_HEX(sysConf.mac[i])<<F(":"):infoSerial<<_HEX(sysConf.mac[i])<<endl;
}
}



#ifdef OTA_ENABLE
    const char defaultPassword[] PROGMEM = QUOTE(DEFAULT_OTA_PASSWORD);
    void setupOTA(void)
    {       char passwordBuf[16];
            if (!sysConf.getOTApwd(passwordBuf, sizeof(passwordBuf))) 
                        {
                        strcpy_P(passwordBuf,defaultPassword);
                        errorSerial<<F("DEFAULT password for OTA API. Use otapwd command to set")<<endl;
                        }

            ArduinoOTA.begin(Ethernet.localIP(), QUOTE(DEFAULT_OTA_USERNAME), passwordBuf, InternalStorage, sysConfStream);
            ArduinoOTA.setCustomHandler(httpHandler);
            infoSerial<<F("OTA initialized\n");

    }
#else 
void setupOTA(void) {};
#endif

void setupSyslog()
{
  #ifdef SYSLOG_ENABLE
   uint16_t syslogPort = 514;
   short n = 0;
   aJsonObject *udpSyslogArr = NULL;

   if (syslogInitialized) return;
   if (lanStatus<HAVE_IP_ADDRESS) return;
   if (!root) return;

        syslogRetry = 0;
        udpSyslogArr = aJson.getObjectItem(root, "syslog");
        if (udpSyslogArr && (n = aJson.getArraySize(udpSyslogArr))) {
        char *syslogServer = getStringFromJson(udpSyslogArr, 0);
         
        if (n>1) syslogPort = aJson.getArrayItem(udpSyslogArr, 1)->valueint;
        if (!syslogServer || !*syslogServer || !syslogPort) return;

        _inet_ntoa_r(Ethernet.localIP(),syslogDeviceHostname,sizeof(syslogDeviceHostname));
        infoSerial<<F("Syslog params:")<<syslogServer<<":"<<syslogPort<<":"<<syslogDeviceHostname<<endl;

        if (!udpSyslogClient.begin(SYSLOG_LOCAL_SOCKET)) {
            syslogRetry = millisNZ();
            return;
        }
        IPAddress destination;
        if (destination.fromString(syslogServer)) udpSyslog.server(destination, syslogPort);
        else udpSyslog.server(syslogServer, syslogPort);
        udpSyslog.deviceHostname(syslogDeviceHostname);

        if (mqttArr) deviceName = getStringFromJson(mqttArr, 0);
        if (deviceName) udpSyslog.appName(deviceName);
            else udpSyslog.appName(lighthub);
        udpSyslog.defaultPriority(LOG_KERN);
        syslogInitialized=true;
        infoPending = true;

        infoSerial<<F("UDP Syslog initialized.\n");
      }
  #endif
}

#if not defined (NOIP)
lan_status lanLoop() {

    #ifdef SYSLOG_ENABLE
    if (syslogRetry && !configLocked && lanStatus >= LIBS_INITIALIZED &&
        isTimeOver(syslogRetry, millis(), 10000UL)) setupSyslog();
    #endif
    #ifdef NOETHER
    lanStatus=DO_NOTHING;//-14;
    #endif
    switch (lanStatus) {

        case INITIAL_STATE:

              statusLED.set(ledRED|((configLoaded)?ledBLINK:0));

            #if  defined(WIFI_ENABLE)
                onInitialStateInitLAN(); // Moves state to AWAITING_ADDRESS or HAVE_IP_ADDRESS
            #else
                if (Ethernet.linkStatus() != LinkOFF)   onInitialStateInitLAN(); // Moves state to AWAITING_ADDRESS or HAVE_IP_ADDRESS
            #endif

            break;

        case AWAITING_ADDRESS:

        #if defined(WIFI_ENABLE)
            if (WiFi.status() == WL_CONNECTED)
            {
               infoSerial<<F("WiFi connected. IP address: ")<<WiFi.localIP()<<endl;
               wifiInitialized = true;
               lanStatus = HAVE_IP_ADDRESS;

                #ifdef MDNS_ENABLE

                char mdnsName[32] = "LightHub";
                SetBytes(sysConf.mac+4,2,mdnsName+8);   
                mdnsName[8+4]='\0'; 

                if (!MDNS.begin(mdnsName)) 
                errorSerial<<F("Error setting up MDNS responder!")<<endl;
                else    infoSerial<<F("mDNS responder started: ")<<mdnsName<<F(".local")<<endl;
                MDNS.addService("http", "tcp", OTA_PORT);

                #endif
            }
            else
     //       if (millis()>WiFiAwaitingTime)
              if (isTimeOver(WiFiAwaitingTime,millis(),WIFI_TIMEOUT))
            {
                errorSerial<<F("\nProblem with WiFi!");
                WiFi.reconnect();
                return lanStatus = DO_REINIT;
            }
        #else
            lanStatus = HAVE_IP_ADDRESS;
        #endif
        break;

        case HAVE_IP_ADDRESS:
        setupSyslog();
        if (!initializedListeners)
        {
                debugSerial<<F("Setup OTA")<<endl;
                setupOTA();
                #ifdef _artnet
                            if (artnet) artnet->begin();
                #endif

                #ifdef IPMODBUS
                debugSerial<<F("Setup IPModbus")<<endl;
                setupIpmodbus();
                #endif
                initializedListeners = true;
        }
        lanStatus = LIBS_INITIALIZED;
        break;

        case LIBS_INITIALIZED:
            statusLED.set(ledRED|ledGREEN|((configLoaded)?ledBLINK:0));
            if (configLocked) return LIBS_INITIALIZED;      
            if (sysConf.getLoadHTTPConfig())
               {     
                    if (!configOk)
                            {
                            if (loadConfigFromHttp()==200) lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
                            else if (configLoaded)   {
                                                        infoSerial<<F("Continue with previously loaded config")<<endl;
                                                        lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
                                                        }
                            
                            else if (Ethernet.localIP()) lanStatus = DO_READ_RE_CONFIG;

                            else lanStatus = DO_REINIT; //Load from NVRAM
                            }
                        else 
                            {
                            infoSerial<<F("Config is valid")<<endl;
                            lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;  
                            }
               } else 
               {
                   if (configLoaded)
                      lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;  
                   else 
                      lanStatus = DO_READ_RE_CONFIG;  

                   infoSerial<<F("Loading config from portal disabled. use get ON to enable")<<endl;    
               }        
            break;

        case IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER:
            wdt_res();
            statusLED.set(ledRED|ledGREEN|((configLoaded)?ledBLINK:0));
            if (!mqttArr || ((aJson.getArraySize(mqttArr)) < 2)) 
                {
                infoSerial<<F("No MQTT configured")<<endl;    
                lanStatus=OPERATION_NO_MQTT;
                } 
            else ip_ready_config_loaded_connecting_to_broker();
            break;

        case RETAINING_COLLECTING:
            //if (millis() > timerLanCheckTime) 
            if (isTimeOver(timerLanCheckTime,millis(),TIMEOUT_RETAIN))
            {
                char buf[MQTT_TOPIC_LENGTH+1];

                //Unsubscribe from status topics..
                //strncpy_P(buf, outprefix, sizeof(buf));
                setTopic(buf,sizeof(buf),T_OUT);
                strncat(buf, "+/+/#", sizeof(buf)); // Subscribing only on separated command/parameters topics
                mqttClient.unsubscribe(buf);

                #ifdef CANDRV
                setTopic(buf,sizeof(buf),T_ROOT);
                LHCAN.subscribeTopics(buf,sizeof(buf));
                #endif
                
                onMQTTConnect();

                #ifdef CRYPT
                setTopic(buf,sizeof(buf),T_ROOT);
                strncat(buf, "+/$salt", sizeof(buf));      // Only on separated cmd/val topics
                mqttClient.subscribe(buf);
                #endif

                lanStatus = OPERATION;//3;
                infoSerial<<F("MQTT: Accepting commands...\n");
            }
            break;
        case OPERATION:
            statusLED.set(ledGREEN|((configLoaded)?ledBLINK:0));
            if (!mqttClient.connected()) lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;//2;
            else if (infoPending) {
                infoPending = false;
                if (!publishControllerInfo(mqttClient)) ethClient.stop();
            }
            break;

        case DO_REINIT: // Pause and re-init LAN
             #ifdef SYSLOG_ENABLE
             stopSyslog();
             #endif
             //if (mqttClient.connected()) mqttClient.disconnect();  // Hmm hungs then cable disconnected
             // problem here - if no sockets - DHCP will failed. finally (())
             timerLanCheckTime = millis();// + 5000;
             lanStatus = REINIT;
             statusLED.set(ledRED|((configLoaded)?ledBLINK:0));
             break;

        case REINIT: // Pause and re-init LAN

            //if (millis() > timerLanCheckTime)
            if (isTimeOver(timerLanCheckTime,millis(),TIMEOUT_REINIT))
                {
                lanStatus = INITIAL_STATE;
                }
            break;

        case DO_RECONNECT: // Pause and re-connect MQTT
            if (mqttClient.connected()) mqttClient.disconnect();
            timerLanCheckTime = millis();// + 5000;
            lanStatus = RECONNECT;

            /*
            #if defined(WIFI_ENABLE)
            if (WiFi.status() != WL_CONNECTED) 
                    {
                    infoSerial<<"Reconnecting WiFi"<<endl;    
                    lanStatus = INITIAL_STATE;
                    WiFi.disconnect();
                    WiFi.reconnect();
                    }

            #endif
            */
            break;

        case RECONNECT:
            //if (millis() > timerLanCheckTime)
            if (isTimeOver(timerLanCheckTime,millis(),TIMEOUT_RECONNECT))

                lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;//2;
            break;

       case DO_READ_RE_CONFIG: 
           timerLanCheckTime = millis();
           lanStatus=READ_RE_CONFIG;
             break;

       case AWAITING_CONFIG: 
           if (isTimeOver(timerLanCheckTime,millis(),TIMEOUT_REINIT_NOT_CONFIGURED))
                                                    lanStatus=DO_REINIT;
             break;             

       case READ_RE_CONFIG: // Restore config from FLASH, re-init LAN
#if defined(CANDRV) && defined(OTA_ENABLE)
            if (can_http::active) { timerLanCheckTime = millis(); break; }
#endif
            switch (loadConfigFromEEPROM()) 
            {
              case 1: lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
                break;

              case -1: //Temporary busy
                 if (isTimeOver(timerLanCheckTime,millis(),TIMEOUT_RELOAD))
                 {
                    errorSerial<<F("30s EEPROM is not reloaded. Reboot");
                    softRebootFunc();
                 }
                 break;
                case 0: 
                lanStatus = AWAITING_CONFIG;
                timerLanCheckTime = millis();
                break;

             }    
            break;

        case DO_GET:
            if (mqttClient.connected()) mqttClient.disconnect();
            setFirstBroker();
            timerLanCheckTime = millis();// + 5000;
            lanStatus = GET;
            break;

        case GET:
            statusLED.set(ledRED|ledGREEN|((configLoaded)?ledBLINK:0));
            if (configLocked) return GET;      
            lanStatus = GET_IN_PROGRESS;
            if (loadConfigFromHttp()==200) lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
                            else if (configLoaded)   {
                                                        infoSerial<<F("Continue with previously loaded config")<<endl;
                                                        lanStatus = IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
                                                        }
                            
                            else if (Ethernet.localIP()) lanStatus = DO_READ_RE_CONFIG;

                            else lanStatus = DO_REINIT; //Load from NVRAM
                           
            break;      


        case DO_NOTHING:
        case OPERATION_NO_MQTT:
        case GET_IN_PROGRESS:
        ;
    }


    {

#if defined(ARDUINO_ARCH_AVR) || defined(__SAM3X8E__) || defined (NRF5)
        wdt_dis();
        if (lanStatus >= HAVE_IP_ADDRESS)
        {
        int etherStatus = 0;
        if (!DHCP_failures) etherStatus = Ethernet.maintain();

        #ifndef Wiz5500
        #define NO_LINK 5
        if (Ethernet.linkStatus() == LinkOFF) etherStatus = NO_LINK;
        #endif

            switch (etherStatus) {
                   case NO_LINK:
                    errorSerial<<F("\nNo link")<<endl;
                    lanStatus = DO_REINIT;
                    break;
                case DHCP_CHECK_RENEW_FAIL:
                    errorSerial<<F("Error: renewed fail")<<endl;
                    lanStatus = DO_REINIT;
                    break;

                case DHCP_CHECK_RENEW_OK:
                    infoPending = true;
                    infoSerial<<F("Renewed success. IP address:");
                    printIPAddress(Ethernet.localIP());
                    infoSerial<<endl;
                    break;

                case DHCP_CHECK_REBIND_FAIL:
                    errorSerial<<F("Error: rebind fail")<<endl;
              ///      if (mqttClient.connected()) mqttClient.disconnect(); ??
                    //timerLanCheckTime = millis();// + 1000;
                    lanStatus = DO_REINIT;
                    break;

                case DHCP_CHECK_REBIND_OK:
                    infoPending = true;
                    infoSerial<<F("Rebind success. IP address:");
                    printIPAddress(Ethernet.localIP());
                    infoSerial<<endl;
                    break;

                default:
                    break;

            }
            
          }
        wdt_en();
#endif
    }

    return lanStatus;

}


void onMQTTConnect(){
  char topic[64] = "";
  char buf[128] = "";

  // High level homie topics publishing
  //strncpy_P(topic, outprefix, sizeof(topic));
  setTopic(topic,sizeof(topic),T_DEV);
  strncat_P(topic, state_P, sizeof(topic)-1);
  strncpy_P(buf, ready_P, sizeof(buf)-1);
  mqttClient.publish(topic,buf,true);

  //strncpy_P(topic, outprefix, sizeof(topic));
  setTopic(topic,sizeof(topic),T_DEV);
  strncat_P(topic, name_P, sizeof(topic)-1);
  strncpy_P(buf, nameval_P, sizeof(buf)-1);
  strncat_P(buf,(verval_P),sizeof(buf)-1);
  mqttClient.publish(topic,buf,true);
  // Publish in OPERATION, outside callbacks and after the retained phase.
  infoPending = true;

  //strncpy_P(topic, outprefix, sizeof(topic));
  setTopic(topic,sizeof(topic),T_DEV);
  strncat_P(topic, stats_P, sizeof(topic)-1);
  strncpy_P(buf, statsval_P, sizeof(buf)-1);
  mqttClient.publish(topic,buf,true);

#ifdef CRYPT
    RNG.rand((uint8_t *) &cryptoSalt,sizeof(cryptoSalt));
    setTopic(topic,sizeof(topic),T_DEV);
    //strncat_P(topic, stats_P, sizeof(topic)-1);
    //strncat(topic, "/", sizeof(topic));
    strncat_P(topic, salt_P, sizeof(topic)-1);
    printUlongValueToStr(buf, cryptoSalt);
    mqttClient.publish(topic,buf,true);
#endif    

  #ifndef NO_HOMIE

//  strncpy_P(topic, outprefix, sizeof(topic));
  setTopic(topic,sizeof(topic),T_DEV);
  strncat_P(topic, homie_P, sizeof(topic)-1);
  strncpy_P(buf, homiever_P, sizeof(buf)-1);
  mqttClient.publish(topic,buf,true);
  configLocked++;
  if (items) {
    char datatype[32]="\0";
    char format [64]="\0";
      aJsonObject * item = items->child;
      
      int nodesLen=0;
      while (items && item) {
          if (item->type == aJson_Array && aJson.getArraySize(item)>0) {
///              strncat(buf,item->name,sizeof(buf));
///              strncat(buf,",",sizeof(buf));
                 nodesLen+=strlen(item->name)+1;
                  switch (  aJson.getArrayItem(item, I_TYPE)->valueint) {
                      case CH_THERMO:
                      strncpy_P(datatype,float_P,sizeof(datatype)-1);
                      format[0]=0;
                      break;

                      case CH_RELAY:
                      case CH_GROUP:
                      strncpy_P(datatype,int_P,sizeof(datatype)-1);
                      strncpy_P(format,intformat_P,sizeof(format)-1);
                      break;

                      case  CH_RGBW:
                      case  CH_RGBWW:
                      case  CH_RGB:
                      strncpy_P(datatype,color_P,sizeof(datatype)-1);
                      strncpy_P(format,hsv_P,sizeof(format)-1);
                      break;
                      case  CH_DIMMER:
                      case  CH_MODBUS:
                      case  CH_PWM:
                      case  CH_VCTEMP:
                      case  CH_VC:
                      strncpy_P(datatype,int_P,sizeof(datatype)-1);
                      strncpy_P(format,intformat_P,sizeof(format)-1);
                      break;
                  } //switch

                  setTopic(topic,sizeof(topic),T_DEV);
                  strncat(topic,item->name,sizeof(topic)-1);
                  strncat(topic,"/cmd/",sizeof(topic)-1);
                  strncat_P(topic,datatype_P,sizeof(topic));
                  mqttClient.publish_P(topic,enum_P,true);

                  setTopic(topic,sizeof(topic),T_DEV);
                  strncat(topic,item->name,sizeof(topic)-1);
                  strncat(topic,"/cmd/",sizeof(topic)-1);
                  strncat_P(topic,format_P,sizeof(topic));
                  mqttClient.publish_P(topic,enumformat_P,true);

                  setTopic(topic,sizeof(topic),T_DEV);
                  strncat(topic,item->name,sizeof(topic)-1);
                  strncat(topic,"/set/",sizeof(topic)-1);
                  strncat_P(topic,datatype_P,sizeof(topic)-1);
                  mqttClient.publish(topic,datatype,true);

                  if (format[0])
                  {
                  setTopic(topic,sizeof(topic),T_DEV);
                  strncat(topic,item->name,sizeof(topic)-1);
                  strncat(topic,"/set/",sizeof(topic));
                  strncat_P(topic,format_P,sizeof(topic)-1);
                  mqttClient.publish(topic,format,true);
                  }
          }  //if
         yield(); 
         item = item->next; 
         }   //while

          //strncpy_P(topic, outprefix, sizeof(topic));
          setTopic(topic,sizeof(topic),T_DEV);
          strncat_P(topic, nodes_P, sizeof(topic)-1);
          //debugSerial<<topic<<"->> "<<nodesLen<<endl;
          
          mqttClient.beginPublish(topic,nodesLen-1,true);
          item = items->child;
          while (items && item)
          {
                if (item->type == aJson_Array && aJson.getArraySize(item)>0) 
                {
                    mqttClient.write((uint8_t*)item->name,strlen(item->name));
                    if (item->next) mqttClient.write(',');
                }
         yield(); 
         item = item->next; 
         }   
          mqttClient.endPublish(); 
  }
configLocked--;
#endif
}

void setFirstBroker()
{
if (!brokers) return;
if (brokersArr) mqttArr = brokersArr->child;
infoSerial<<F("MQTT: set first broker")<<endl;
}

void setNextBroker()
{
if (!brokers) return;
mqttArr = mqttArr->next;
if (!mqttArr) setFirstBroker();
    else infoSerial << F("MQTT: tryiyng nenxt broker")<<endl;
}

void ip_ready_config_loaded_connecting_to_broker() {

    int port = 1883;
    char empty = 0;
    short n = 0;
    char *user = &empty;
    char passwordBuf[16] = "";
    char *password = passwordBuf;

    if (mqttClient.connected())
        {
          //mqttClient.setKeepAlive(10);  
          lanStatus = RETAINING_COLLECTING;
          return;
        }

    if (!mqttArr || ((n = aJson.getArraySize(mqttArr)) < 2)) //At least device name and broker IP must be configured
        {
          errorSerial<<F("MQTT: At least device name and broker IP must be configured")<<endl;  
          lanStatus = DO_READ_RE_CONFIG;
          return;
        }


    deviceName = getStringFromJson(mqttArr, 0);
    if (!deviceName) deviceName = (char*) lighthub;

    infoSerial<<F("Device Name:")<<deviceName<<endl;
    
    #if defined  (MDNS_ENABLE) && ! defined (WIFI_ENABLE)             
     if (!mdns.setName(deviceName))
                      errorSerial<<("Error updating MDNS name!")<<endl;
                else    infoSerial<<F("mDNS name updated: ")<<deviceName<<F(".local")<<endl;
    #endif

//debugSerial<<F("N:")<<n<<endl;

    char *servername = getStringFromJson(mqttArr, 1);
    if (n >= 3) port = aJson.getArrayItem(mqttArr, 2)->valueint;
    if (n >= 4) user = getStringFromJson(mqttArr, 3);
    //if (!loadFlash(OFFSET_MQTT_PWD, passwordBuf, sizeof(passwordBuf)) && (n >= 5))
    if (!sysConf.getMQTTpwd(passwordBuf, sizeof(passwordBuf)) && (n >= 5))
        {
            password = getStringFromJson(mqttArr, 4);
            infoSerial<<F("Using MQTT password from config")<<endl;
        }

    mqttClient.setServer(servername, port);
    mqttClient.setCallback(mqttCallback);

    char willMessage[16];
    char willTopic[32];

    strncpy_P(willMessage,disconnected_P,sizeof(willMessage));

      //  strncpy_P(willTopic, outprefix, sizeof(willTopic));
    setTopic(willTopic,sizeof(willTopic),T_DEV);

    strncat_P(willTopic, state_P, sizeof(willTopic));


    infoSerial<<F("\nMQTT: Attempting connection to ")<<servername<<F(":")<<port<<F(" user:")<<user<<F(" ...");
        if (!strlen(user))
          {
            user = NULL;
            password= NULL;
          }
        //    wdt_dis();  //potential unsafe for ethernetIdle(), but needed to avoid cyclic reboot if mosquitto out of order
    if (mqttClient.connect(deviceName, user, password,willTopic,MQTTQOS1,true,willMessage))
          {
            mqttErrorRate = 0;
            infoSerial<<F("connected as ")<<deviceName <<endl;
            configOk = true;
            // ... Temporary subscribe to status topic
            char buf[MQTT_TOPIC_LENGTH+1];

            setTopic(buf,sizeof(buf),T_OUT);
            strncat(buf, "+/+/#", sizeof(buf));      // Only on separated cmd/val topics
            mqttClient.subscribe(buf);

            //Subscribing for command topics
            //strncpy_P(buf, inprefix, sizeof(buf));
            setTopic(buf,sizeof(buf),T_BCST);
            strncat(buf, "#", sizeof(buf));
            debugSerial.println(buf);
            mqttClient.subscribe(buf);

            setTopic(buf,sizeof(buf),T_DEV);
            strncat(buf, "#", sizeof(buf));
            debugSerial.println(buf);
            mqttClient.subscribe(buf);

            //onMQTTConnect();
            // if (_once) {DMXput(); _once=0;}
            lanStatus = RETAINING_COLLECTING;//4;
            timerLanCheckTime = millis();// + 5000;
            infoSerial<<F("MQTT: Awaiting for retained topics")<<endl;
        } else
           {
            errorSerial<<F("MQTT: failed, rc=")<<mqttClient.state()<<F(" try again in 5 seconds")<<endl;
            setNextBroker();
            timerLanCheckTime = millis();// + 5000;
#ifdef RESTART_LAN_ON_MQTT_ERRORS
            mqttErrorRate++;
                        if(mqttErrorRate>50){
                            errorSerial<<F("MQTT: Too many connection errors. Restart LAN")<<endl;
                            mqttErrorRate=0;
#ifdef RESET_PIN
                            resetHard();
#endif
                            lanStatus=DO_REINIT;// GO INITIAL_STATE;
                            return;
                        }
#endif

            lanStatus = DO_RECONNECT;//12;
        }

}


void onInitialStateInitLAN() {
#if defined(WIFI_ENABLE)

#if defined(WIFI_MANAGER_DISABLE)
    if(WiFi.status() != WL_CONNECTED) {
                WiFi.mode(WIFI_STA); // ESP 32 - WiFi.disconnect(); instead
                infoSerial<<F("WIFI AP/Password:")<<QUOTE(ESP_WIFI_AP)<<F("/")<<QUOTE(ESP_WIFI_PWD)<<endl;

                #ifndef ARDUINO_ARCH_ESP32
                wifi_set_macaddr(STATION_IF,sysConf.mac); //ESP32 to check
                #endif

                WiFi.begin(QUOTE(ESP_WIFI_AP), QUOTE(ESP_WIFI_PWD));

          //      int wifi_connection_wait = 10000;


          //      while (WiFi.status() != WL_CONNECTED && wifi_connection_wait > 0) {
          //          delay(500);
          //          wifi_connection_wait -= 500;
          //          debugSerial<<".";
          //          yield();
          //      }
          //      wifiInitialized = true; //???
            }
#endif
lanStatus = AWAITING_ADDRESS;
WiFiAwaitingTime = millis();// + 60000L;
return;
            
/*
if (WiFi.status() == WL_CONNECTED) {
        infoSerial<<F("WiFi connected. IP address: ")<<WiFi.localIP()<<endl;
        wifiInitialized = true;
        lanStatus = HAVE_IP_ADDRESS;//1;
//setupOTA();

    } else
    {
        errorSerial<<F("\nProblem with WiFi!");
        lanStatus = DO_REINIT;
        //timerLanCheckTime = millis() + DHCP_RETRY_INTERVAL;
    }
*/
#else // Ethernet connection

    IPAddress ip, dns, gw, mask;
    int res = 1;
    infoSerial<<F("Starting lan")<<endl;
    bool loadAddressRes = sysConf.getIP(ip); 
    if (    loadAddressRes &&
            (!sysConf.getDHCPfallback() || (DHCP_failures >= DHCP_ATTEMPTS_FALLBACK)) 
        )
       {
        infoSerial<<F("Loaded from flash IP:");
        printIPAddress(ip);
        if (sysConf.getDNS(dns)) {
            infoSerial<<F(" DNS:");
            printIPAddress(dns);
            if (sysConf.getGW(gw)) {
                infoSerial<<F(" GW:");
                printIPAddress(gw);
                if (sysConf.getMask(mask)) {
                    infoSerial<<F(" MASK:");
                    printIPAddress(mask);
                    Ethernet.begin(sysConf.mac, ip, dns, gw, mask);
                } else Ethernet.begin(sysConf.mac, ip, dns, gw);
            } else Ethernet.begin(sysConf.mac, ip, dns);
        } else Ethernet.begin(sysConf.mac, ip);
    infoSerial<<endl;
    lanStatus = HAVE_IP_ADDRESS;
    }
    else {
        infoSerial<<F("\nuses DHCP\n");
        wdt_dis();

        #if defined(ARDUINO_ARCH_STM32)
                res = Ethernet.begin(sysConf.mac);
        #else
                res = Ethernet.begin(sysConf.mac, 12000);
        #endif
        wdt_en();
        wdt_res();


    if (res == 0) {
        errorSerial<<F("Failed to configure Ethernet using DHCP. You can set ip manually!")<<F("'ip [ip[,dns[,gw[,subnet]]]]' - set static IP\n");
        DHCP_failures++;
        lanStatus = DO_REINIT;//-10;
        //timerLanCheckTime = millis();// + DHCP_RETRY_INTERVAL;
#ifdef RESET_PIN
        resetHard();
#endif
    } else {
        infoSerial<<F("Got IP address:");
        ip=Ethernet.localIP();
        printIPAddress(ip);

        infoSerial<<endl;

        sysConf.setIP(ip);

        dns=Ethernet.dnsServerIP();
        sysConf.setDNS(dns);

        gw=Ethernet.gatewayIP();
        sysConf.setGW(gw);

        mask=Ethernet.subnetMask();
        sysConf.setMask(mask);

        sysConf.setDHCPfallback(true);

        DHCP_failures = 0;
        lanStatus = HAVE_IP_ADDRESS;
    }
  }//DHCP

        #ifdef MDNS_ENABLE
        char mdnsName[32] = "LightHub";
        SetBytes(sysConf.mac+4,2,mdnsName+8);

        if(!mdns.begin(Ethernet.localIP(), mdnsName))
                        errorSerial<<F("Error setting up MDNS responder!")<<endl;
                else    infoSerial<<F("mDNS responder started.")<<endl;    

        mdns.removeAllServiceRecords();

        char txtRecord[32] = "\x10mac=";
        memset(txtRecord+5,0,sizeof(txtRecord)-5);
        SetBytes(sysConf.mac,6,txtRecord+5);
        //txtRecord[17]=0;
       
        strncat(mdnsName,"._http",sizeof(mdnsName));
        if (!mdns.addServiceRecord(mdnsName, OTA_PORT, MDNSServiceTCP, txtRecord))  
                        errorSerial<<("Error setting up service record!")<<endl;
                else    infoSerial<<F("Service record: ")<<mdnsName<<F(".local")<<endl;             
        #endif

#endif //Ethernet
}

void printCurentLanConfig() {
    infoSerial << F("Current LAN config(ip,dns,gw,subnet):");
    printIPAddress(Ethernet.localIP());
    #if not defined(ESP8266) and not defined(ESP32)
    printIPAddress(Ethernet.dnsServerIP());
    #endif
    printIPAddress(Ethernet.gatewayIP());
    printIPAddress(Ethernet.subnetMask());

}

#endif //NOIP

void resetHard() {
#ifdef RESET_PIN
    infoSerial<<F("Reset Arduino with digital pin ");
    infoSerial<<QUOTE(RESET_PIN);
    delay(500);
    pinMode(RESET_PIN, OUTPUT);
    digitalWrite(RESET_PIN,LOW);
    delay(500);
    digitalWrite(RESET_PIN,HIGH);
    delay(500);
#endif
}


int cmdFunctionHelp(int arg_cnt, char **args)
{
    printFirmwareVersionAndBuildOptions();
    #if not defined (NOIP)
    printCurentLanConfig();
    #endif
//    printFreeRam();
    infoSerial<<F("\nUse these commands: 'help' - this text\n"
                          "'mac de:ad:be:ef:fe:00' set and store MAC-address in EEPROM\n"
                          "'ip [ip[,dns[,gw[,subnet]]]]' - set static IP\n"
                          "'save' - save current config in NVRAM; ON|OFF - enable/disable autosave\n"
#if defined(NOIP) && defined(CANDRV)
                          "'get' - request config from CAN master\n"
#else
                          "'get' [host[:port][/base]] - set portal and fetch (default 80/cnf), ON|OFF - download on startup\n"
#ifdef CANDRV
                          "'can get <id>' - request a CAN node to refresh its config\n"
#endif
#endif
                          "'load' - load config from NVRAM\n"
                          "'pwd' - define and store MQTT password\n"
                          "'otapwd' - define and store HTTP API password\n"
                          "'log [serial_loglevel] [udp_loglevel]' - define log level (0..9)\n"
                          "'kill' - test watchdog\n"
                          "'clear' - clear EEPROM\n"
                          
#ifndef OWIRE_DISABLE
                          "'search' - search 1-wire dev\n"
#endif                          
#ifdef LH_CAN_OTA_APP
                          "'reboot ota' - enter LightSpot Boot\n"
#endif
                          "'reboot' - reboot controller");
return 200;                            
}



int cmdFunctionKill(int arg_cnt, char **args) {
    for (byte i = 1; i < 20; i++) {
        delay(1000);
        infoSerial<<i;
    };
return 500;    
}

int cmdFunctionReboot(int arg_cnt, char **args) {
#if defined(CANDRV) && defined(OTA_ENABLE) && !defined(NOIP)
    if (can_http::active) return 409;
#endif
#ifdef LH_CAN_OTA_APP
    if (arg_cnt == 2 && !strcmp(args[1], "ota")) return lightspot_app::reboot();
#endif
#ifdef CANDRV
    // A build without LightSpot Boot must never treat "reboot ota" as "reboot".
    if (arg_cnt != 1) return 400;
#endif
    infoSerial<<F("Soft rebooting...");
    softRebootFunc();
return 500;    
}

#ifndef OWIRE_DISABLE

int cmdFunctionSearch(int arg_cnt, char **args) {
    //infoSerial<<F("searching");
    owSearch();
return 200;    
}
#endif

bool  applyConfig() {
    if (!root || configLocked) return false;
configLocked++;
infoSerial<<F("Applying config")<<endl;
items = aJson.getObjectItem(root, "items");
topics = aJson.getObjectItem(root, "topics");
inputs = aJson.getObjectItem(root, "in");
brokersArr = aJson.getObjectItem(root, "mqtt");

#ifdef CANDRV
LHCAN.begin(); //Applying updated CAN addr
#endif

if (brokersArr && brokersArr->child && (brokersArr->child->type == aJson_Array))
{
    infoSerial<<F("Brokers configured:")<<(brokers=aJson.getArraySize(brokersArr))<<endl;
    mqttArr = brokersArr->child;
    
}
else 
    mqttArr=brokersArr;

setupSyslog();


#ifdef _dmxin
    int itemsCount;
    dmxArr = aJson.getObjectItem(root, "dmxin");
    if (dmxArr && (itemsCount = aJson.getArraySize(dmxArr))) {
        DMXinSetup(itemsCount * 4);
        infoSerial<<F("DMX in started. Channels:")<<itemsCount * 4<<endl;
    }
#endif
#ifdef _dmxout
    int maxChannels;
    short numParams;
    aJsonObject *dmxoutArr = aJson.getObjectItem(root, "dmx");
    if (dmxoutArr &&  (numParams=aJson.getArraySize(dmxoutArr)) >=1 ) {
        maxChannels = aJson.getArrayItem(dmxoutArr, numParams-1)->valueint;

        #ifdef _artnet
          aJsonObject *artnetArr = aJson.getObjectItem(root, "artnet");
          if (artnetArr)
          {   
             uint8_t artnetMinCh = 1;
             uint8_t artnetMaxCh = maxChannels;  
             short artnetNumParams;

             if (artnetNumParams=aJson.getArraySize(artnetArr)>=2)
             {
                 artnetMinCh = aJson.getArrayItem(artnetArr, 0)->valueint;
                 if (artnetMinCh<1) artnetMinCh = 1; 
                 artnetMaxCh = aJson.getArrayItem(artnetArr, 1)->valueint;
                 if (artnetMaxCh>maxChannels) artnetMaxCh=maxChannels;
             } 
             infoSerial<<F("Artnet start. Channels:")<<artnetMinCh<<F("-")<<artnetMaxCh<<endl;
             artnetSetup();
             artnetSetChans(artnetMinCh,artnetMaxCh);
             //artnetInitialized=true;
          }  
        #endif
        DMXoutSetup(maxChannels);
        infoSerial<<F("DMX out started. Channels: ")<<maxChannels<<endl;
        debugSerial<<F("Free:")<<freeRam()<<endl;
        
     
    }
#endif
#ifdef _modbus
    modbusObj = aJson.getObjectItem(root, "modbus");
#endif

#ifdef _owire
    owArr = aJson.getObjectItem(root, "ow");
    if (owArr && !owReady) {
        //aJsonObject *item = owArr->child;
        owReady = owSetup();
        if (owReady) infoSerial<<F("One wire Ready\n");
    }
#endif


// Digital output related Items initialization
    pollingItem=NULL;
    if (items) {
        aJsonObject * item = items->child;
        while (item) {
            if (item->type == aJson_Array && aJson.getArraySize(item)>1) {
                Item it(item);
                if (it.isValid() && !it.Setup()) {
                  //Legacy Setup
                    short inverse = 0;
                    int pin=it.getArg();
                    if (pin<0) {pin=-pin; inverse = 1;}
                    int cmd = it.getCmd();
                    switch (it.itemType) {
                        case CH_THERMO:
                            if (cmd<1) it.setCmd(CMD_OFF); 
                            it.setFlag(FLAG_COMMAND);
                            if (it.itemVal) it.setFlag(FLAG_PARAMETERS);
                            
                            if (isProtectedPin(pin)) {errorSerial<<F("pin protected: ")<<pin<<endl; break;}

                            pinMode(pin, OUTPUT);
                            digitalWrite(pin, false); //Initially, all thermostates are LOW (OFF for electho heaters, open for water NO)
                            debugSerial<<F("Thermo:")<<pin<<F("=LOW")<<F(";");
                            break;
                        case CH_RELAY:
                        {
                            int k;
                            pinMode(pin, OUTPUT);
                            if (isProtectedPin(pin)) digitalWrite (pin,LOW); 
                            else
                            {
                                if (inverse)
                                digitalWrite(pin, k = ((cmd == CMD_ON) ? LOW : HIGH));
                                else
                                digitalWrite(pin, k = ((cmd == CMD_ON) ? HIGH : LOW));
                                debugSerial<<F("Pin:")<<pin<<F("=")<<k<<F(";");
                            }
                        }
                            break;
                    } //switch
                } //isValid
            }  //if
            yield();
            item = item->next;
        }
        pollingItem = items->child;
    }
    debugSerial<<endl;

   inputSetup();

    printConfigSummary();
configLoaded=true;
#if not defined (NOIP)   
if (ethClient.connected()) 
                    {
                    ethClient.stop(); //Refresh MQTT connection
                    lanStatus=IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
                    }
#else
lanStatus=IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER; ///change
#endif                    
if (lanStatus == OPERATION_NO_MQTT) lanStatus=IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;

configLocked--;
return configLoaded;
}

void printConfigSummary() {
    infoSerial<<F("\nConfigured:")<<F("\nitems ");
    printBool(items);
    infoSerial<<F("\ninputs ");
    printBool(inputs);
#ifndef MODBUS_DISABLE
    infoSerial<<F("\nmodbus v1 (+)");
//    printBool(modbusObj);
#endif
#ifndef MBUS_DISABLE
    infoSerial<<F("\nmodbus v2");
    printBool(modbusObj);
#endif
    infoSerial<<F("\nmqtt ");
    printBool(mqttArr);
#ifdef _owire
    infoSerial<<F("\n1-wire ");
    printBool(owArr);
#endif
#ifdef SYSLOG_ENABLE
    infoSerial<<F("\nSyslog ");
    printBool(syslogInitialized);
#endif
#ifdef _artnet
    infoSerial<<F("\nArtnet ");
    printBool(artnet);
#endif

    infoSerial << endl;
    infoSerial<<F("RAM=")<<freeRam()<<endl;
}

int cmdFunctionLoad(int arg_cnt, char **args) {
#if defined(CANDRV) && defined(OTA_ENABLE) && !defined(NOIP)
 if (can_http::active) return 409;
#endif
/*
    if (!loadConfigFromEEPROM()) 
                                    {
                                        lanStatus=DO_REINIT;
                                        return 500;
                                         }
 */
#if defined(NOIP) && defined(CANDRV)
 if (arg_cnt != 1 || configLocked) return 400;
 return loadConfigFromEEPROM() == 1 ? 200 : 500;
#else
 lanStatus=DO_READ_RE_CONFIG;
 return 200;                                   
#endif
}


int loadConfigFromEEPROM()
{
    if (configLocked) return -1;
    infoSerial<<F("Loading Config from EEPROM")<<endl;
    sysConf.parseOffset = 0;
    flashstr storedTag;
    if (!sysConf.readETAG(storedTag)) {
        sysConf.stored = StoredConfig::Invalid;
        return 0;
    }
    // Stopping a channel can run Modbus idle callbacks, including HTTP
    // polling. Keep the parser cursor independent of OTA and LHC3 reads.
    flashStream source;
    if (!source.openConfig('r')) {
        sysConf.stored = StoredConfig::Unknown;
#ifdef FS_STORAGE
        if (!SPIFFS.exists("/config.json")) sysConf.stored = StoredConfig::Absent;
#endif
        return 0;
    }
    configLocked++;

    if (source.peek() == '{') {
        debugSerial<<F("JSON detected")<<endl;
        if (root) cleanConf(1);  

        aJsonStream as(&source);
        root = aJson.parse(&as);
        if (!root) sysConf.parseOffset = source.position();
        source.close();
        if (!root) {
            errorSerial<<F("load failed")<<endl;
            sysConf.stored = StoredConfig::Invalid;
            configLocked--;
            return 0;
        }
        infoSerial<<F("Loaded from EEPROM")<<endl;    
 //       debugSerial.print(aJson.print(root));
        configLocked--;
        if (!applyConfig()) {
            sysConf.stored = StoredConfig::Invalid;
            return 0;
        }
        sysConf.stored = StoredConfig::Present;
        sysConf.setETAG(storedTag);
        return 1;
    }
    sysConf.stored = source.available() ? StoredConfig::Invalid : StoredConfig::Absent;
    source.close();
    infoSerial<<F("No stored config")<<endl;
    configLocked--;
    return 0;
}



int cmdFunctionSave(int arg_cnt, char **args)
{ 
if (arg_cnt>1)
{
    if (arg_cnt != 2) return 400;
    const bool enable = !strcasecmp_P(args[1],ON_P);
    if (!enable && strcasecmp_P(args[1],OFF_P)) return 400;
    if (!sysConf.setSaveSuccedConfig(enable)) return 500;
    infoPending = true;
    infoSerial<<F("Config autosave:")<<sysConf.getSaveSuccedConfig()<<endl;
    return 200;
}
    if (!root) return 500;
    infoPending = true;
    if (!sysConf.beginConfigWrite()) return 500;
    
    aJsonStream jsonEEPROMStream = aJsonStream(&sysConfStream);
    infoSerial<<F("Saving config to EEPROM..");
    const bool complete = aJson.print(root, &jsonEEPROMStream) != EOF;
    if (!sysConf.finishConfigWrite(sysConf.activeETAG(), complete)) return 500;
    infoSerial<<F("Saved to EEPROM")<<endl;
return 200;
}


int cmdFunctionLoglevel(int arg_cnt, char **args)
{
    if (arg_cnt < 2 || arg_cnt > 3) return 400;
    for (int i = 1; i < arg_cnt; ++i)
        if (!args[i] || args[i][0] < '0' || args[i][0] > '9' || args[i][1]) return 400;
    systemConfigFlags flags = sysConf.getConfigFlags();
    flags.serialDebugLevel = args[1][0] - '0';
    if (arg_cnt == 3) flags.udpDebugLevel = args[2][0] - '0';
    if (!sysConf.setConfigFlags(flags)) return 500;
    serialDebugLevel = flags.serialDebugLevel;
    if (arg_cnt == 3) udpDebugLevel = flags.udpDebugLevel;
    infoPending = true;
    infoSerial<<F("Serial debug level:")<<serialDebugLevel<<F("\nSyslog debug level:")<<udpDebugLevel<<endl;
    return 200;
}

#if not defined (NOIP)
int cmdFunctionIp(int arg_cnt, char **args)
{
    IPAddress ip0(0, 0, 0, 0);
    IPAddress ip;
/*
    #if defined(ARDUINO_ARCH_AVR) || defined(__SAM3X8E__) || defined(NRF5)
    DNSClient dns;
    #define _inet_aton(cp, addr)   dns._inet_aton(cp, addr)
    #else
    #define _inet_aton(cp, addr)   _inet_aton(cp, addr)
    #endif
*/

  //  switch (arg_cnt) {
    //    case 5:
            if (arg_cnt>4 && _inet_aton(args[4], ip)) sysConf.setMask(ip);
            else sysConf.setMask(ip0);
    //    case 4:
            if (arg_cnt>3 && _inet_aton(args[3], ip)) sysConf.setGW(ip);
            else sysConf.setGW(ip0);
    //    case 3:
            if (arg_cnt>2 && _inet_aton(args[2], ip)) sysConf.setDNS(ip);
            else sysConf.setDNS(ip0);
    //    case 2:
            if (arg_cnt>1 && _inet_aton(args[1], ip)) sysConf.setIP(ip);
            else sysConf.setIP(ip0);
    //        break;

    //    case 1: //dynamic IP
       if (arg_cnt==1)
       {
        sysConf.setIP(ip0);
        infoSerial<<F("Set dynamic IP\n");
      }
/*
            IPAddress current_ip = Ethernet.localIP();
            IPAddress current_mask = Ethernet.subnetMask();
            IPAddress current_gw = Ethernet.gatewayIP();
            IPAddress current_dns = Ethernet.dnsServerIP();
            saveFlash(OFFSET_IP, current_ip);
            saveFlash(OFFSET_MASK, current_mask);
            saveFlash(OFFSET_GW, current_gw);
            saveFlash(OFFSET_DNS, current_dns);
            debugSerial<<F("Saved current config(ip,dns,gw,subnet):");
            printIPAddress(current_ip);
            printIPAddress(current_dns);
            printIPAddress(current_gw);
            printIPAddress(current_mask); */
    //}
    infoSerial<<F("Saved\n");
    sysConf.setDHCPfallback(false);
    return 200;
}

int cmdFunctionOTAPwd(int arg_cnt, char **args)
{ //char empty[]="";
    if (arg_cnt)
         sysConf.setOTApwd(args[1]);
    else sysConf.setOTApwd();
    infoSerial<<F("OTA Password updated\n");
    return 200;
}



static bool forcePortalFetch = false;

int cmdFunctionGet(int arg_cnt, char **args) {
#if defined(CANDRV) && defined(OTA_ENABLE)
    if (can_http::active) return 409;
#endif

if (arg_cnt>1)
{
    if (arg_cnt != 2) return 400;
    infoPending = true;
    if (!strcasecmp_P(args[1],ON_P)) return sysConf.setLoadHTTPConfig(true) ? 200 : 500;
    if (!strcasecmp_P(args[1],OFF_P)) return sysConf.setLoadHTTPConfig(false) ? 200 : 500;
    if (!provisioning::serverPort(args[1])) return 400;
#ifdef DEVICE_NAME
    // Reject a base that cannot fit the build-specific filename before persisting it.
    flashstr address;
    strcpy(address, args[1]);
    provisioning::ConfigURI uri;
    if (!provisioning::makeURI(uri, provisioning::splitBase(address), sysConf.mac, QUOTE(DEVICE_NAME)))
        return 400;
#endif
    if (!sysConf.setServer(args[1]) || !sysConf.setLoadHTTPConfig(true)) return 500;
    forcePortalFetch = true;
    infoSerial<<args[1]<<F(" Saved")<<endl;
}

if (lanStatus>=HAVE_IP_ADDRESS)
{

lanStatus = DO_GET;
return 200;
/*
let Re-Get will be only in safe time 
int retCode=loadConfigFromHttp();
    if (retCode==200)
    {
       lanStatus =IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
       return 200;
    }
    else if (retCode == -1)
    {
     debugSerial<<F("Releasing socket and retry")<<endl;   
     configOk=false;
     lanStatus=LIBS_INITIALIZED;
     ethClient.stop(); // Release MQTT socket
     return 201; 
    }
    // Not Loaded
    if (configLoaded) lanStatus =IP_READY_CONFIG_LOADED_CONNECTING_TO_BROKER;
       else lanStatus = DO_READ_RE_CONFIG;
    return retCode; 
    */
}
errorSerial<<F("No IP adress")<<endl;
return 500;
}

#ifdef CANDRV
static int cmdFunctionCan(int count, char **args) {
    if (count != 3 || strcmp(args[1], "get")) return 400;
    char *end;
    long id = strtol(args[2], &end, 10);
    if (*end || id < 1 || id > 255) return 400;
    return LHCAN.sendGet(static_cast<uint8_t>(id)) ? 200 : 409;
}
#endif
#elif defined(CANDRV)
int cmdFunctionGet(int count, char **) {
    if (count != 1) return 400;
    return !configLocked && LHCAN.refreshConfig() ? 200 : 409;
}
#endif //NOIP

int cmdFunctionSetMac(int arg_cnt, char **args) {
    char dummy;
    uint8_t mac[6];
    if (sscanf(args[1], "%x:%x:%x:%x:%x:%x%c", &mac[0], &mac[1], &mac[2], &mac[3], &mac[4], &mac[5], &dummy) < 6) {
        errorSerial<<F("could not parse: ")<<args[1];
        return 400;
    }
    sysConf.setMAC(mac);
    infoPending = true;
    printMACAddress();
    
    #ifdef CANDRV
    LHCAN.lookupMAC();
    #endif

    infoSerial<<F("Updated\n");
    return 200;
}
int cmdFunctionClearEEPROM(int arg_cnt, char **args){
   #ifdef FS_STORAGE
   if (SPIFFS.format()) infoSerial<<F("FS Formatted\n");
   #endif
    sysConf.stored = StoredConfig::Unknown;
    infoPending = true;
    if (!sysConf.clear() || !sysConfStream.openConfig('w')) return 500;
    sysConfStream.clearWriteError();
    sysConfStream.close();
    if (sysConfStream.getWriteError()) return 500;
    sysConf.stored = StoredConfig::Absent;
   return 200;
}

int cmdFunctionPwd(int arg_cnt, char **args)
{ //char empty[]="";
    if (arg_cnt)
         sysConf.setMQTTpwd(args[1]);
    else sysConf.setMQTTpwd();
    infoSerial<<F("MQTT Password updated\n");
    return 200;
}


void printBool(bool arg) { (arg) ? infoSerial<<F("+") : infoSerial<<F("-"); }

#if not defined(NOIP)

#if defined(ARDUINO_ARCH_AVR)
static flashstr receivedTag; // AVR HTTPClient uses a plain callback
static void headerHandlerProc(String header) {
    if (!strncasecmp_P(header.c_str(), PSTR("ETag:"), 5))
        provisioning::parseTag(header.c_str() + 5, receivedTag);
}
#endif

static int applyPortalConfig(const char *tag) {
    if (root && root->type != aJson_Object) {
        aJson.deleteItem(root);
        root = NULL;
    }
    if (!root || !applyConfig()) {
        sysConf.setETAG("");
        errorSerial<<F("Config load failed")<<endl;
        return 0;
    }
    sysConf.setETAG(tag);
    forcePortalFetch = false;
    if (sysConf.getSaveSuccedConfig() && cmdFunctionSave(0, NULL) != 200)
        errorSerial<<F("Config not saved")<<endl;
    return 200;
}

int loadConfigFromHttp()
{
    //macAddress * mac = sysConf.getMAC();
    int responseStatusCode = 0;
    provisioning::ConfigURI URI;
    flashstr configServer;
    const uint16_t port = sysConf.readPortal(configServer);
    if (!port) return -1;
    const char *base = provisioning::splitBase(configServer);
#ifdef DEVICE_NAME
    if (!provisioning::makeURI(URI, base, sysConf.mac, QUOTE(DEVICE_NAME))) return -1;
#else
    if (!provisioning::makeURI(URI, base, sysConf.mac)) return -1;
#endif
    infoSerial<<F("Config URI: http://")<<configServer<<URI<<endl;
    char *colon = strchr(configServer, ':');
    if (colon) *colon = 0;
    char conditional[MAXFLASHSTR+2] = "";
    if (!forcePortalFetch && configLoaded && sysConf.activeETAG()[0]) {
        conditional[0] = '"';
        strcpy(conditional+1, sysConf.activeETAG());
        strcat(conditional, "\"");
    }
#if defined(ARDUINO_ARCH_AVR)
    receivedTag[0] = 0;
#else
    flashstr receivedTag = "";
#endif

#if defined(ARDUINO_ARCH_AVR)
    FILE *configStream;
    //wdt_dis();
    //if (freeRam()<512) cleanConf();

    HTTPClient hclient(configServer, port);

    http_client_parameter get_header[] = {
    {"If-None-Match",NULL},{NULL,NULL}
    };
    get_header[0].value = conditional;
    

    debugSerial<<F("free ")<<freeRam()<<endl;delay(100);
    hclient.setHeaderHandler(headerHandlerProc);
    // FILE is the return STREAM type of the HTTPClient
    configStream = hclient.getURI(URI,NULL,conditional[0] ? get_header : NULL);
    responseStatusCode = hclient.getLastReturnCode();
    debugSerial<<F("http retcode ")<<responseStatusCode<<endl;delay(100);
    //wdt_en();
    
    if (configStream != NULL) {
        if (responseStatusCode == 200) {

            infoSerial<<F("got Config\n"); delay(500);
            aJsonFileStream as = aJsonFileStream(configStream);
        if (!cleanConf(0))
        {
            errorSerial<<F("Get aborted")<<endl;
            hclient.closeStream(configStream); 
            return 500;
        }
            root = aJson.parse(&as);
            hclient.closeStream(configStream);  // this is very important -- be sure to close the STREAM

            return applyPortalConfig(receivedTag);

        } 
        else if (responseStatusCode == 304) 
        {
            infoSerial<<F("Config not changed\n");
            hclient.closeStream(configStream); 
            return responseStatusCode;
        }
        else 
          {
            errorSerial<<F("ERROR: Server returned ");
            hclient.closeStream(configStream); 
            errorSerial<<responseStatusCode<<endl;
            return responseStatusCode;
           }

    } else {
        debugSerial<<F("failed to connect\n");
            return -1;
           }
#endif
#if defined(__SAM3X8E__) || defined(ARDUINO_ARCH_STM32) || defined (NRF5) //|| defined(ARDUINO_ARCH_AVR)//|| defined(ARDUINO_ARCH_ESP32) //|| defined(ARDUINO_ARCH_ESP8266)
    #if defined(WIFI_ENABLE)
    WiFiClient configEthClient;
    #else
    EthernetClient configEthClient;
    #endif
    //String response;
    HttpClient htclient = HttpClient(configEthClient, configServer, port);
    //htclient.stop(); //_socket =MAX
    htclient.setHttpResponseTimeout(4000);
    wdt_res();
    //debugSerial<<"making GET request");get
    debugSerial<<F("Before request: Free:")<<freeRam()<<endl;
    htclient.beginRequest();
    responseStatusCode = htclient.get(URI);
    if (conditional[0]) htclient.sendHeader("If-None-Match",conditional);
    htclient.endRequest();

    if (responseStatusCode == HTTP_SUCCESS)
    {
    // read the status code and body of the response
    responseStatusCode = htclient.responseStatusCode();
    
    while (htclient.headerAvailable()) 
        if (htclient.readHeaderName().equalsIgnoreCase("ETAG"))
            provisioning::parseTag(htclient.readHeaderValue().c_str(), receivedTag);
   
    //response = htclient.responseBody();
   
    wdt_res();
    infoSerial<<F("HTTP Status code: ")<<responseStatusCode<<endl;

    if (responseStatusCode == 200) {
        aJsonStream socketStream = aJsonStream(&htclient);
        debugSerial<<F("Free:")<<freeRam()<<endl;
        if (!cleanConf(0))
        {
            errorSerial<<F("Get aborted")<<endl;
            htclient.stop();
            return 500;
        }

        debugSerial<<F("Configuration cleaned")<<endl;
        debugSerial<<F("Free:")<<freeRam()<<endl;
        //root = aJson.parse((char *) response.c_str());
        root = aJson.parse(&socketStream);
        htclient.stop();
        return applyPortalConfig(receivedTag);
      } 
        else if (responseStatusCode == 304) 
      {
          errorSerial<<F("Config not changed\n");
           htclient.stop();
          return responseStatusCode;
      }
       else  {
          errorSerial<<F("Config retrieving failed\n");
           htclient.stop();
          return responseStatusCode;
      }
    } 
     else    
    {
        errorSerial<<F("Connect failed\n");
        return -1;
    }
#endif

#if defined(ARDUINO_ARCH_ESP8266) || defined(ARDUINO_ARCH_ESP32) //|| defined (NRF5)
    #if defined(WIFI_ENABLE)
        WiFiClient configEthClient;
    #else
        EthernetClient configEthClient;
    #endif

    HTTPClient httpClient;

    const char *headerKeys[] = {"ETag"};
    if (!httpClient.begin(configEthClient, configServer, port, URI)) return -1;
    if (conditional[0]) httpClient.addHeader("If-None-Match", conditional);
    httpClient.collectHeaders(headerKeys,1);
    responseStatusCode = httpClient.GET();

    if (responseStatusCode > 0) {
        infoSerial.printf("[HTTP] GET... code: %d\n", responseStatusCode);
        if (responseStatusCode == HTTP_CODE_OK) 
        {
            WiFiClient * stream = httpClient.getStreamPtr();
            if (stream)
            {
            aJsonStream socketStream = aJsonStream(stream);
            provisioning::parseTag(httpClient.header("ETag").c_str(), receivedTag);
            //String response = httpClient.getString();
            //debugSerial<<response;
        if (!cleanConf(0))
        {
            errorSerial<<F("Get aborted")<<endl;
            httpClient.end();
            return 500;
        }
            //root = aJson.parse((char *) response.c_str());
            root = aJson.parse(&socketStream);
    
            httpClient.end();
            } else
                    {   
                        httpClient.end();
                        return -1;
                    }
            return applyPortalConfig(receivedTag);
        } 
        else if (responseStatusCode == HTTP_CODE_NOT_MODIFIED) 
        {
          httpClient.end();
          errorSerial<<F("Config not changed\n");
          return responseStatusCode;
        } 
        else
        {        
            httpClient.end();
            errorSerial<<F("Config retrieving failed\n");
            return responseStatusCode;
        }
    } else 
        {
        errorSerial.printf("[HTTP] GET... failed, error: %s\n", httpClient.errorToString(responseStatusCode).c_str());
        httpClient.end();
        return responseStatusCode;
        }
#endif
}

#endif //NOIP

void preTransmission() {
#ifdef CONTROLLINO
    // set DE and RE on HIGH
    PORTJ |= B01100000;
#else
    if (TXEnablePin>0) digitalWrite(TXEnablePin, 1);
#endif
}

void postTransmission() {
    #ifdef CONTROLLINO
    // set DE and RE on LOW
		PORTJ &= B10011111;
    #else
    if (TXEnablePin>0) digitalWrite(TXEnablePin, 0);
    #endif
}

void TimerHandler(void)
{   
    timerCount=micros(); 
     if (configLoaded && !timerHandlerBusy) 
                    {
                    timerHandlerBusy++;  
                    interrupts();  
                    
                    inputLoop(CHECK_INTERRUPT);
                    #ifdef DMX_SMOOTH
                    DMXOUT_propagate();
                    #endif
                    timerHandlerBusy--;
                    }
    timerCount=micros()-timerCount;  
}

#if defined(__SAM3X8E__) && defined (TIMER_INT)
int16_t attachTimer(double microseconds, timerCallback callback, const char* TimerName)
{  
    if (timerNumber!=-1) return timerNumber;

    DueTimerInterrupt dueTimerInterrupt = DueTimer.getAvailable();
    dueTimerInterrupt.attachInterruptInterval(microseconds, callback);
    timerNumber = dueTimerInterrupt.getTimerNumber();
    debugSerial<<TimerName<<F(" attached to Timer(")<<timerNumber<<F(")")<<endl;
    //DueTimer.Timers[timerNumber].irq
    NVIC_SetPriority(TC0_IRQn,2);
    debugSerial << "USART0 prio:" << NVIC_GetPriority (USART0_IRQn)<< " TC0 prio:" << NVIC_GetPriority (TC0_IRQn)<<endl;

  return timerNumber;
}
#endif

#if defined(ARDUINO_ARCH_STM32) && defined (TIMER_INT)
STM32Timer ITimer0(TIM1);

int16_t attachTimer(double microseconds, timerCallback callback, const char* TimerName)
{  
    if (timerNumber!=-1) return timerNumber;
	// Interval in microsecs
	if (ITimer0.attachInterruptInterval(microseconds, callback))
	{
		debugSerial.print(F("Starting ITimer0 OK"));
        timerNumber = 0;
	}
	else
		debugSerial.println(F("Can't set ITimer0. Select another freq. or timer"));
  return timerNumber;
}

#endif

#if defined(__SAM3X8E__) && defined (PULSEPIN12)
#define MATURA_PULSE 100
#define MATURA_PERIOD 2500

void maturaTimerHandler(void){ }

volatile int maturaTimerNumber = -1;
int16_t attachMaturaTimer()
{  
    if (maturaTimerNumber==-1) 
                {
                    DueTimerInterrupt dueTimerInterrupt =  DueTimerInterrupt(8);
                    dueTimerInterrupt.attachInterruptInterval(MATURA_PERIOD*1000, maturaTimerHandler);
                    maturaTimerNumber = dueTimerInterrupt.getTimerNumber();
                    TC_SetRB(TC2,2,REG_TC2_RC2 - (REG_TC2_RC2  / MATURA_PERIOD * MATURA_PULSE));
                    REG_TC2_CMR2 |=  TC_CMR_BCPB_SET | TC_CMR_BCPC_CLEAR | TC_CMR_EEVT_XC0; // on CTR==A -> SET; on CTR == C - CLEAR pin, enable TIOB as out
                }
    debugSerial<<F("Matura attached to Timer(")<<maturaTimerNumber<<F(")")<<endl;            
    //pinMode(11,OUTPUT); //PIO_PD7B_TIOA8  PERIPH_B //T7
    pinMode(12,OUTPUT); //PIO_PD8B_TIOB8  PERIPH_B //T8
    
    // Memo for some future use timers:
    //pinMode(2,OUTPUT); //PIO_PB25B_TIOA0 PERIPH_B
    //pinMode(13,OUTPUT);//PIO_PB27B_TIOB0 PERIPH_B

    //pinMode(3,OUTPUT); //PIO_PC28B_TIOA7 PERIPH_B
    //pinMode(10,OUTPUT);//PIO_PC29B_TIOB7 PERIPH_B

    //pinMode(5,OUTPUT); //PIO_PC25B_TIOA6 PERIPH_B
    //pinMode(4,OUTPUT); //PIO_PC26B_TIOB6 PERIPH_B

    // 11 & 12 pins example (TC2 ch2 (#8) A & B channels for some future use) 
    //REG_PIOD_PDR = PIO_PD7 | PIO_PD8;
    //REG_PIOD_ABSR |= PIO_PD7 | PIO_PD8;
    //REG_TC2_CMR2 |= TC_CMR_ACPA_SET | TC_CMR_ACPC_CLEAR  | TC_CMR_BCPB_SET | TC_CMR_BCPC_CLEAR | TC_CMR_EEVT_XC0;
    //TC_SetRA(TC2,2,1000000);TC_SetRB(TC2,2,1500000);

    REG_PIOD_PDR = PIO_PD8; //Disabling PD8 IO - move to pereferia
    REG_PIOD_ABSR |= PIO_PD8; //Select Pereferia B
    //REG_TC2_CMR2 |=  TC_CMR_BCPB_SET | TC_CMR_BCPC_CLEAR | TC_CMR_EEVT_XC0; // on CTR==A -> SET; on CTR == C - CLEAR pin, enable TIOB as out

  

    //REG_PIOD_WPMR = PIO_WPMR_WPKEY(0x50494f) | 1;  //Write protect whole IOD
  return maturaTimerNumber;
}
#else 
int16_t attachMaturaTimer(){return 0;};
#endif

#if defined(WIFI_ENABLE)
#if defined (ESP32)
void WiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info)
{
    debugSerial.printf("[WiFi-event] event: %d\n", event);

    switch (event) {
        case SYSTEM_EVENT_WIFI_READY: 
            debugSerial.println("WiFi interface ready");
            break;
        case SYSTEM_EVENT_SCAN_DONE:
            debugSerial.println("Completed scan for access points");
            break;
        case SYSTEM_EVENT_STA_START:
            debugSerial.println("WiFi client started");
            break;
        case SYSTEM_EVENT_STA_STOP:
            debugSerial.println("WiFi client stopped");
            //changeState(MYSTATE_OFFLINE);
            break;
        case SYSTEM_EVENT_STA_CONNECTED:
            debugSerial.println("Connected to access point");
            break;
        case SYSTEM_EVENT_STA_DISCONNECTED:
            debugSerial.println("Disconnected from WiFi access point");
            WiFi.reconnect();
            break;
        case SYSTEM_EVENT_STA_AUTHMODE_CHANGE:
            debugSerial.println("Authentication mode of access point has changed");
            break;
        case SYSTEM_EVENT_STA_GOT_IP:
            debugSerial.print("Obtained IP address: ");
            //Serial.println(WiFi.localIP());
            //Serial.println("WiFi connected");
            //Serial.print("IP address: ");
            debugSerial.println(IPAddress(info.got_ip.ip_info.ip.addr));

            //changeState(MYSTATE_ONLINE);

            break;
        case SYSTEM_EVENT_STA_LOST_IP:
            debugSerial.println("Lost IP address and IP address is reset to 0");
            //changeState(MYSTATE_OFFLINE);
            break;
        case SYSTEM_EVENT_STA_WPS_ER_SUCCESS:
            debugSerial.println("WiFi Protected Setup (WPS): succeeded in enrollee mode");
            break;
        case SYSTEM_EVENT_STA_WPS_ER_FAILED:
            debugSerial.println("WiFi Protected Setup (WPS): failed in enrollee mode");
            break;
        case SYSTEM_EVENT_STA_WPS_ER_TIMEOUT:
            debugSerial.println("WiFi Protected Setup (WPS): timeout in enrollee mode");
            break;
        case SYSTEM_EVENT_STA_WPS_ER_PIN:
            debugSerial.println("WiFi Protected Setup (WPS): pin code in enrollee mode");
            break;
        case SYSTEM_EVENT_AP_START:
            debugSerial.println("WiFi access point started");
            break;
        case SYSTEM_EVENT_AP_STOP:
            debugSerial.println("WiFi access point  stopped");
            break;
        case SYSTEM_EVENT_AP_STACONNECTED:
            debugSerial.println("Client connected");
            break;
        case SYSTEM_EVENT_AP_STADISCONNECTED:
            debugSerial.println("Client disconnected");
            break;
        case SYSTEM_EVENT_AP_STAIPASSIGNED:
            debugSerial.println("Assigned IP address to client");
            break;
        case SYSTEM_EVENT_AP_PROBEREQRECVED:
            debugSerial.println("Received probe request");
            break;
        case SYSTEM_EVENT_GOT_IP6:
            debugSerial.println("IPv6 is preferred");
            break;
        case SYSTEM_EVENT_ETH_START:
            debugSerial.println("Ethernet started");
            break;
        case SYSTEM_EVENT_ETH_STOP:
            debugSerial.println("Ethernet stopped");
            break;
        case SYSTEM_EVENT_ETH_CONNECTED:
            debugSerial.println("Ethernet connected");
            break;
        case SYSTEM_EVENT_ETH_DISCONNECTED:
            debugSerial.println("Ethernet disconnected");
            break;
        case SYSTEM_EVENT_ETH_GOT_IP:
            debugSerial.println("Obtained IP address");
            break;
        default: break;
    }
}
#endif
#endif

void setup_main() {

  #if (SERIAL_BAUD)
            #if defined(debugSerialPort) && !defined(NOSERIAL)    
            #if defined(ARDUINO_ARCH_STM32)
            configureSerialPins(debugSerialPort, DEBUG_RX_PIN, DEBUG_TX_PIN);
            #endif
            debugSerialPort.begin(SERIAL_BAUD);
            #endif
  #else 

  #if not defined (__SAM3X8E__) && defined (debugSerialPort) && !defined(NOSERIAL)
  #if defined(ARDUINO_ARCH_STM32)
  configureSerialPins(debugSerialPort, DEBUG_RX_PIN, DEBUG_TX_PIN);
  #endif
  debugSerialPort.begin();
  #endif
  delay(1000);
  #endif

  #ifndef ESP_EEPROM_SIZE
  #define ESP_EEPROM_SIZE 4096-10
  #endif

  #if defined (FS_STORAGE)
    #if defined(FS_PREPARE)
            //Initialize File System
            #if defined ARDUINO_ARCH_ESP32
            if(SPIFFS.begin(true))
            #else 
            if(SPIFFS.begin())
            #endif
            {
            #if defined(debugSerialPort) && !defined(NOSERIAL)    
                debugSerialPort.println("SPIFFS Initialize....ok");
            #endif    
            }
            else
            {
            #if defined(debugSerialPort) && !defined(NOSERIAL)        
                debugSerialPort.println("SPIFFS Initialization...failed");
            #endif    
            }
    #endif
 #else
    #if defined(ESP8266) || defined(ESP32)
        EEPROM.begin(ESP_EEPROM_SIZE); 
        int streamSize = EEPROM.length();
        sysConfStream.setSize(streamSize-EEPROM_offsetJSON);
        debugSerial<<F("FLASH Init: ")<<streamSize<<endl;
    #endif
 #endif
//debugSerialPort << "Checkin EEPROM integrity (signature)"<<endl;

bool needClean = false;
#ifdef CONFIG_CLEAN_PIN
pinMode(CONFIG_CLEAN_PIN,INPUT_PULLUP);
int i = 0;
while  ((digitalRead(CONFIG_CLEAN_PIN)==LOW) && !needClean)
{
    
    statusLED.set(ledRED);
        delay(500);
    statusLED.set(ledGREEN);
        delay(500);
    statusLED.set(ledBLUE);
        delay(500);
    if (i>4) needClean = true;
    i++;    
}

//if (needClean) cmdFunctionClearEEPROM(0, NULL);
#endif

    if (!sysConf.isValidSysConf() || needClean) 
                {
                #if defined(debugSerialPort) && !defined(NOSERIAL)    
                debugSerialPort.println(F("Initializing EEPROM."));    
                #endif
                cmdFunctionClearEEPROM(0, NULL);
                //sysConf.clear();
                } 
       else  debugSerial << F("EEPROM signature ok")<<endl;                          
  //  scan_i2c_bus();

  serialDebugLevel=sysConf.getSerialDebuglevel();
  udpDebugLevel=sysConf.getUdpDebuglevel();

   #if defined(__SAM3X8E__) || defined(ARDUINO_ARCH_STM32)
  memset(&UniqueID,0,sizeof(UniqueID));
  #endif

   #if defined(M5STACK)
   // Initialize the M5Stack object
   M5.begin();
  #endif

    setupCmdArduino();
    printFirmwareVersionAndBuildOptions();

    
#ifdef SD_CARD_INSERTED
    sd_card_w5100_setup();
#endif
  //  Serial.print("Sig4=");
  //  Serial.println(FLASH_START[0],HEX); 


//#if not defined(NOIP)  
     setupMacAddress(); //тут почему-то не считывается из флэш
//#endif     

#ifdef _modbus
        #ifdef CONTROLLINO
        //set PORTJ pin 5,6 direction (RE,DE)
        DDRJ |= B01100000;
        //set RE,DE on LOW
        PORTJ &= B10011111;
        #else
        if (TXEnablePin>0) pinMode(TXEnablePin, OUTPUT);
        #endif

    #if defined (ARDUINO_ARCH_ESP32)
    modbusSerial.begin(MODBUS_SERIAL_BAUD,MODBUS_SERIAL_PARAM,MODBUS_UART_RX_PIN,MODBUS_UART_TX_PIN);
    #elif defined (ARDUINO_ARCH_STM32)
    configureSerialPins(modbusSerial, MODBUS_UART_RX_PIN, MODBUS_UART_TX_PIN);
    modbusSerial.begin(MODBUS_SERIAL_BAUD,MODBUS_SERIAL_PARAM);
    #else
    modbusSerial.begin(MODBUS_SERIAL_BAUD,MODBUS_SERIAL_PARAM);
    #endif


    node.idle(&modbusIdle);
    node.preTransmission(preTransmission);
    node.postTransmission(postTransmission);
#endif

    delay(20);
    //owReady = 0;


#if not defined (NOIP)
    mqttClient.setCallback(mqttCallback);

//#ifdef _artnet
//    artnetSetup();
//#endif
#if defined(WIFI_ENABLE)
#if defined (ESP32)
WiFi.onEvent(WiFiEvent);
#endif
#endif

#if defined(WIFI_ENABLE) and not defined(WIFI_MANAGER_DISABLE)
//    WiFiManager wifiManager;
    wifiManager.setTimeout(180);

#if defined(ESP_WIFI_AP) and defined(ESP_WIFI_PWD)
    wifiInitialized = wifiManager.autoConnect(QUOTE(ESP_WIFI_AP), QUOTE(ESP_WIFI_PWD));
#else
    wifiInitialized = wifiManager.autoConnect();
#endif

#endif

    delay(LAN_INIT_DELAY);//for LAN-shield initializing

    #if defined(W5500_CS_PIN) && ! defined(WIFI_ENABLE)
        Ethernet.init(W5500_CS_PIN);
        infoSerial<<F("Use W5500 pin: ");
        infoSerial<<QUOTE(W5500_CS_PIN)<<endl;
    #endif

 #endif //NOIP      

#ifdef CANDRV
LHCAN.begin();
#endif

loadConfigFromEEPROM();    

#ifdef CANDRV
LHCAN.lookupMAC();
#endif
}

void printFirmwareVersionAndBuildOptions() {
    infoSerial<<F("\nLazyhome.ru LightHub controller ")<<F(QUOTE(PIO_SRC_REV))<<F(" C++ version:")<<F(QUOTE(__cplusplus))<<endl;

infoSerial<<F("\nConfig server:")<<F(CONFIG_SERVER);

#ifdef CUSTOM_FIRMWARE_MAC
infoSerial<<F("\nFirmware MAC Address " QUOTE(CUSTOM_FIRMWARE_MAC));
#endif

printBuildOptions(infoSerial);
infoSerial<<endl;

//    WDT_Disable( WDT ) ;
#if defined(__SAM3X8E__) || defined(ARDUINO_ARCH_STM32)

    debugSerial<<F("Reading unique identifier")<<endl ;
    ReadUniqueID( UniqueID.UID_Long ) ;

    infoSerial<< F ("ID: ");
    for (byte b = 0 ; b < 4 ; b++)
    infoSerial<< _HEX((unsigned int) UniqueID.UID_Long [b]);
    infoSerial<< endl;
#endif

}



void publishStat(){
  long fr = freeRam();
  char topic[64];
  char intbuf[16];
  uint32_t ut = millis()/1000UL;
  #if not defined (NOIP)
  if (mqttClient.connected()  &&  !ethernetIdleCount) 
  {
    setTopic(topic,sizeof(topic),T_DEV);
    strncat_P(topic, stats_P, sizeof(topic)-1);
    strncat(topic, "/", sizeof(topic));
    strncat_P(topic, freeheap_P, sizeof(topic)-1);
    printUlongValueToStr(intbuf, fr);
    mqttClient.publish(topic,intbuf,true);

    setTopic(topic,sizeof(topic),T_DEV);
    strncat_P(topic, stats_P, sizeof(topic)-1);
    strncat(topic, "/", sizeof(topic));
    strncat_P(topic, uptime_P, sizeof(topic)-1);
    printUlongValueToStr(intbuf, ut);
    mqttClient.publish(topic,intbuf,true);

    setTopic(topic,sizeof(topic),T_DEV);
    strncat_P(topic, state_P, sizeof(topic)-1);
    strncpy_P(intbuf, ready_P, sizeof(intbuf)-1);
    mqttClient.publish(topic,intbuf,true);
  }
#endif //NOIP

#ifdef CRYPT
    RNG.rand((uint8_t *) &cryptoSalt,sizeof(cryptoSalt));
    #if not defined (NOIP)
    if (mqttClient.connected()  &&  !ethernetIdleCount) 
   {
    setTopic(topic,sizeof(topic),T_DEV);
    //strncat_P(topic, stats_P, sizeof(topic)-1);
    //strncat(topic, "/", sizeof(topic));
    strncat_P(topic, salt_P, sizeof(topic)-1);
    printUlongValueToStr(intbuf, cryptoSalt);
    mqttClient.publish(topic,intbuf,true);
   }
    #endif

    #ifdef CANDRV
    LHCAN.salt(cryptoSalt);
    #endif
#endif    

#ifdef CANDRV
LHCAN.upTime(ut);
LHCAN.freeHeap(fr > 0 ? (uint32_t)fr : 0);
#endif
}

void setupMacAddress() {  
#ifdef LH_CAN_OTA_APP
    // Both sides must keep the same identity even with corrupt LHC3.
    lightspot_app::identify(sysConf.mac);
#else
//Check MAC, stored in NVRAM

if (!sysConf.getMAC()) {
    infoSerial<<F("No MAC configured: set firmware's MAC\n");

    #if defined (CUSTOM_FIRMWARE_MAC) //Forced MAC from compiler's directive
    const char *macStr = QUOTE(CUSTOM_FIRMWARE_MAC);//colon(:) separated from build options
    parseBytes(macStr, ':', sysConf.mac, 6, 16);

    sysConf.mac[0]&=0xFE;
    sysConf.mac[0]|=2;

    #elif defined(WIFI_ENABLE)
    //Using original MPU MAC
    WiFi.begin();
    WiFi.macAddress(sysConf.mac);

    #elif defined(__SAM3X8E__) || defined(ARDUINO_ARCH_STM32)
    chip_identity::makeMac(UniqueID.UID_Long, sysConf.mac);

    #elif defined DEFAULT_FIRMWARE_MAC
    uint8_t defaultMac[6] = DEFAULT_FIRMWARE_MAC;//comma(,) separated hex-array, hard-coded
    memcpy(sysConf.mac,defaultMac,6);
    #endif
    }
#endif
    printMACAddress();
}

void setupCmdArduino() {
    //cmdInit(uint32_t(SERIAL_BAUD));
    cmdInit();
    debugSerial<<(F(">>>"));
    cmdAdd("help", cmdFunctionHelp);
    cmdAdd("save", cmdFunctionSave);
    cmdAdd("load", cmdFunctionLoad);
#if !defined(NOIP) || defined(CANDRV)
    cmdAdd("get", cmdFunctionGet);
#endif
#if not defined(NOIP)
#ifdef CANDRV
    cmdAdd("can", cmdFunctionCan);
#endif
#ifndef FLASH_64KB
    cmdAdd("mac", cmdFunctionSetMac);
#endif
    cmdAdd("ip", cmdFunctionIp);
    cmdAdd("otapwd", cmdFunctionOTAPwd);
#endif //NOIP
    cmdAdd("kill", cmdFunctionKill);
    //cmdAdd("req", cmdFunctionReq);

    cmdAdd("pwd", cmdFunctionPwd);
    
    cmdAdd("clear",cmdFunctionClearEEPROM);
    cmdAdd("reboot",cmdFunctionReboot);
    cmdAdd("log",cmdFunctionLoglevel);
    
#ifndef OWIRE_DISABLE
    cmdAdd("search",cmdFunctionSearch);
#endif    
}

void loop_main() { 
  statusLED.poll();

  #if defined(M5STACK)
   // Initialize the M5Stack object
   yield();
   M5.update();
  #endif

    wdt_res();
    yield();
    cmdPoll();

    #if not defined (NOIP)   
    const bool networkReady = lanLoop() > HAVE_IP_ADDRESS;
#if defined(CANDRV) && defined(OTA_ENABLE)
    if (!networkReady && can_http::active) can_http::poll(false);
#endif
    if (networkReady) {
        mqttClient.loop();

        #if defined(OTA_ENABLE)
        yield();
#ifdef CANDRV
        can_http::poll(initializedListeners);
#else
        if (initializedListeners) ArduinoOTA.poll();
#endif
        #endif

#ifdef _artnet
        yield();
        if (artnet && initializedListeners) artnet->read();  ///hung if network not initialized
#endif
#ifdef MDNS_ENABLE
        #ifndef WIFI_ENABLE
        yield();
        mdns.run();
        #elif defined(ARDUINO_ARCH_ESP8266)
        MDNS.update();
        #endif
#endif
   }
#endif //NOIP
 

#ifdef _owire
    yield();
    if (owReady && owArr) owLoop();
#endif

#ifdef _dmxin
    yield();
    DMXCheck();
#endif

    if (items) {
        if (isNotRetainingStatus()) pollingLoop();
        yield();
    }
    thermoLoop(); 
    yield();
    inputLoop(CHECK_INPUT);

    yield();
    inputSensorsLoop();
#if defined (_espdmx)
    yield();
    dmxout.update();
#endif

#ifdef IPMODBUS
if (initializedListeners) ipmodbusLoop();
#endif

#ifdef CANDRV
LHCAN.Poll();
#ifdef LH_CAN_OTA_APP
lightspot_app::poll(LHCAN);
#endif
#endif

}

//static uint32_t tm=0;

void owIdle(void) {
 //   timerCtr++;    
#ifdef _artnet
    if (artnet && initializedListeners && (lanStatus>=HAVE_IP_ADDRESS)) artnet->read();
#endif

wdt_res();
inputLoop(CHECK_INPUT);
//inputLoop(CHECK_INTERRUPT);
/*
    if (isTimeOver(tm,millis(),100))
    {
        tm=millis();
        debugSerial<<F("1WT: Tick")<<endl;
    } 
*/



#if defined (_espdmx)
    yield();
    dmxout.update();
#endif

    return; //?????

#ifdef _dmxin
    yield();
    DMXCheck();
#endif



#ifdef IPMODBUS
if (initializedListeners) ipmodbusLoop();
#endif

#ifdef CANDRV
LHCAN.Poll();
#endif
}

#if not defined (NOIP)   
void ethernetIdle(void){
ethernetIdleCount++;
    wdt_res();
    yield();
    inputLoop(CHECK_INTERRUPT);
    yield();
    cmdPoll();
ethernetIdleCount--;
};
#endif

void modbusIdle(void) {

    wdt_res();
    statusLED.poll();
    yield();
    cmdPoll();
    yield();
    inputLoop(CHECK_INPUT);

#ifdef CANDRV
    LHCAN.Poll();
#endif   

 #if not defined (NOIP)
    if (lanLoop() > HAVE_IP_ADDRESS) 
    { // Begin network runners
        yield();
        mqttClient.loop();      
#ifdef _artnet
        if (artnet && initializedListeners) artnet->read();
#endif
#if defined(OTA_ENABLE)
        yield();
#if defined(CANDRV)
        if (!can_http::busy && !can_http::active)
#endif
        ArduinoOTA.poll();
#endif
#ifdef MDNS_ENABLE
        #ifndef WIFI_ENABLE
        mdns.run();
        #elif defined(ARDUINO_ARCH_ESP8266)
        MDNS.update();
        #endif
#endif        
    } //End network runners

#endif     

#ifdef _dmxin
    DMXCheck();
#endif
#if defined (_espdmx)
    dmxout.update();
#endif
}

volatile int8_t inputLoopBusy = 0;
void inputLoop(short cause) {
    if (!inputs || inputLoopBusy) return;
inputLoopBusy++;

configLocked++;
    bool needCheckUltrasonic = false;
    //if (millis() > timerInputCheck) 
    if (isTimeOver(timerInputCheck,millis(),INTERVAL_CHECK_INPUT))
    {
    if ((cause != CHECK_INTERRUPT) && isTimeOver(ultrasonicInputCheck,millis(),INTERVAL_CHECK_ULTRASONIC)) needCheckUltrasonic=true;
  
        aJsonObject *input = inputs->child;

        while (input) {
            if (input->type == aJson_Object)  {
                 
                 Input in(input);
                 in.Poll(cause);
                 if (needCheckUltrasonic) in.Poll(CHECK_ULTRASONIC);

                // Check for nested inputs
                aJsonObject * inputArray = aJson.getObjectItem(input, "act");
                if  (inputArray && (inputArray->type == aJson_Array || inputArray->type == aJson_Object))
                    {
                      aJsonObject *inputObj = inputArray->child;

                      while(inputObj)
                        {
                          Input in(inputObj,input);
                          in.Poll(cause);
                          if (needCheckUltrasonic) in.Poll(CHECK_ULTRASONIC);

                          //yield();
                          inputObj = inputObj->next;

                        }
                    }
                else
                {
                 //Input in(input);
                 //in.Poll(cause);
                 //if (needCheckUltrasonic) in.Poll(CHECK_ULTRASONIC);
                }
            }
            //yield();
            input = input->next;
        }
        if (cause != CHECK_INTERRUPT) timerInputCheck = millis();
        if (needCheckUltrasonic) {ultrasonicInputCheck = millis(); needCheckUltrasonic=false;}
        inCache.invalidateInputCache();
    }
configLocked--;
inputLoopBusy--;
}


void inputSensorsLoop() {
if (!inputs || inputLoopBusy) return;
//inputLoopBusy++;
//configLocked++;
    if (isTimeOver(timerSensorCheck,millis(),INTERVAL_CHECK_SENSOR))
    {
        configLocked++;
        aJsonObject *input = inputs->child;
        while (input) {
            if ((input->type == aJson_Object)) {
                Input in(input);
                in.Poll(CHECK_SENSOR);
            }
            yield();
            inputLoop(CHECK_INPUT);
            input = input->next;
        }
        timerSensorCheck = millis();
        configLocked--;
    }
//configLocked--;
//inputLoopBusy--;
}



void inputSetup(void) {
infoSerial<<F("Initializing Inputs")<<endl;       
    if (!inputs) return;
configLocked++;
        aJsonObject *input = inputs->child;
        while (input) {
            if ((input->type == aJson_Object)) {
                Input in(input);
                in.setup();
            }
            yield();
            input = input->next;
        }
    #if defined(__SAM3X8E__) && defined (TIMER_INT)  
    // Interval in microsecs
    attachTimer(TIMER_CHECK_INPUT * 1000, TimerHandler, "ITimer");  
    attachMaturaTimer();
    #endif     

    #if defined(ARDUINO_ARCH_STM32) && defined (TIMER_INT)  
    // Interval in microsecs
    attachTimer(TIMER_CHECK_INPUT * 1000, TimerHandler, "ITimer");  
    #endif     
configLocked--;
}

void inputStop(void) {
infoSerial<<F("Stopping Inputs")<<endl;       
    if (!inputs) return;
configLocked++;
        aJsonObject *input = inputs->child;
        while (input) {
            if ((input->type == aJson_Object)) {
                Input in(input);
                in.stop();
            }
            yield();
            input = input->next;
        }
    #if defined(__SAM3X8E__) && defined (TIMER_INT)  
    // Interval in microsecs
    //detachTimer(TIMER_CHECK_INPUT * 1000, TimerHandler, "ITimer");  
    //detachMaturaTimer();

    #endif     
configLocked--;
}

// POLLINT_FAST - as often AS possible every item
// POLLING_1S   - once per second every item
// POLLING_SLOW - just one item every 1S (Note: item::Poll() should return true if some action done - it will postpone next SLOW POLLING)
void pollingLoop(void) {
if (!items) return;   
bool secExpired = isTimeOver(timerPollingCheck,millis(),INTERVAL_SLOW_POLLING);
if (secExpired) timerPollingCheck = millis();

configLocked++;
    aJsonObject * item = items->child;
    while (items && item)
        if (item->type == aJson_Array && aJson.getArraySize(item)>1) {
            Item it(item);
            if (it.isValid()) {
               it.Poll((secExpired)?POLLING_1S:POLLING_FAST);
            } //isValid
            yield();
            item = item->next;
        }  //if
configLocked--;
// SLOW POLLING
    boolean done = false;
    if (lanStatus == RETAINING_COLLECTING) return;
   
    if (secExpired)    
        {
        while (pollingItem && !done) {
            if (pollingItem->type == aJson_Array) {
                Item it(pollingItem);
                uint32_t ret = it.Poll(POLLING_SLOW);
                if (ret)
                {
                 ////// timerPollingCheck = millis();// +  ret;  //INTERVAL_CHECK_MODBUS;
                  done = true;
                }
            }//if
            if (!pollingItem) return; //Config was re-readed
            yield();
            pollingItem = pollingItem->next;
            if (!pollingItem) {
                pollingItem = items->child;
                return;
            } //start from 1-st element
        } //while
    }//if
}

////// Legacy Thermostat code below - to be moved in module /////

enum heaterMode {HEATER_HEAT,HEATER_OFF,HEATER_ERROR};

void thermoRelay(int pin, heaterMode on)
{   
    int thermoPin = abs(pin);
    if(isProtectedPin(thermoPin)) {errorSerial<<F("pin disabled ")<<thermoPin<<endl;return;}
    pinMode(thermoPin, OUTPUT);
    
    if (on == HEATER_ERROR)
            {
            digitalWrite(thermoPin, LOW); 
            debugSerial<<F(" BYPASS")<<endl;
            }

    else if (on == HEATER_HEAT)
            {
            digitalWrite(thermoPin, (pin<0)?LOW:HIGH); 
            debugSerial<<F(" ON")<<endl;
            }
     else   
            {
            digitalWrite(thermoPin, (pin<0)?HIGH:LOW); 
            debugSerial<<F(" OFF")<<endl;
            }       

}

void thermoLoop(void) {

 if (!isTimeOver(timerThermostatCheck,millis(),THERMOSTAT_CHECK_PERIOD))
        return;

timerThermostatCheck = millis();// + THERMOSTAT_CHECK_PERIOD;
publishStat();

#ifndef DISABLE_FREERAM_PRINT
    //(thermostatCheckPrinted) ? 
    debugSerial<<F("RAM=")<<freeRam()<<F(" Locks:")<<configLocked<<F(" Timer:")<<timerCount<<endl;
#endif
 
    if (!items) return;
    //bool thermostatCheckPrinted = false;
    configLocked++;
    for (aJsonObject *thermoItem = items->child; thermoItem; thermoItem = thermoItem->next) {
        if ((thermoItem->type == aJson_Array) && (aJson.getArrayItem(thermoItem, I_TYPE)->valueint == CH_THERMO)) 
        {        
                Item thermostat(thermoItem); //Init Item
                if (!thermostat.isValid()) continue;
                itemCmd thermostatCmd(&thermostat); // Got itemCmd

                thermostatStore tStore;
                tStore.asint=thermostat.getExt();

                int   thermoPin     = thermostat.getArg(0);
                float thermoSetting = thermostatCmd.getFloat();
                int   thermoStateCommand = thermostat.getCmd();
                float curTemp       = (float) tStore.tempX100/100.;
                bool  active        = thermostat.isActive();
                //float overHeatTemp  = thermostat.getFloatArg(1);
                //if (overHeatTemp == 0.) overHeatTemp = THERMO_OVERHEAT_CELSIUS;
                float overHeatTemp  = THERMO_OVERHEAT_CELSIUS;
                debugSerial << F(" Set:") << thermoSetting << F(" Cur:") << curTemp
                            << F(" cmd:") << thermoStateCommand;

                if (tStore.timestamp16) //Valid temperature
                   {        
                        if (isTimeOver(tStore.timestamp16,millisNZ(8,0xFFFF),PERIOD_THERMOSTAT_FAILED >> 8,0xFFFF))
                        {
                        errorSerial<<thermoItem->name<<F(" Alarm Expired\n");
                        #if not defined (NOIP)
                        mqttClient.publish("/alarm/snsr", thermoItem->name);
                        #endif
                        tStore.timestamp16=0; //Stop termostat
                        thermostat.setExt(tStore.asint);
                        thermoRelay(thermoPin,HEATER_ERROR);
                        }
                         else
                         { // Not expired yet
                         #if not defined(NOIP)
                            if (curTemp > overHeatTemp) mqttClient.publish("/alarm/ovrht", thermoItem->name); 
                         #endif   

                            if (!active) thermoRelay(thermoPin,HEATER_OFF);//OFF 
                               else if (curTemp < thermoSetting - THERMO_GIST_CELSIUS) thermoRelay(thermoPin,HEATER_HEAT);//ON
                                    else if (curTemp >= thermoSetting) thermoRelay(thermoPin,HEATER_OFF);//OFF
                                         else debugSerial<<F(" -target zone-")<<endl; // Nothing to do

                         }
                   }
                 else debugSerial<<F(" Expired\n");  
                 //   thermostatCheckPrinted = true;  
        } //item is termostat
    } //for
  configLocked--;


}

