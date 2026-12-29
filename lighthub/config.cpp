#include "config.h"
#include "main.h"
#include "provisioning.h"


String             systemConfig::getMACString()
{
String res;   
for (int i=0; i<6; i++) {res+= ((String(mac[i]>>4,HEX)));res+=((String(mac[i]&0xf,HEX)));}
return res;
}

int systemConfig::openStream(char mode) 
      {
            #if defined(FS_STORAGE)
            return stream->open("/config.bin",mode);
            #else
            return stream->open(FN_CONFIG_BIN,mode);
            #endif
            //stream->setSize(SYSCONF_SIZE);
        };

bool             systemConfig::isValidSysConf()
{    
     if (!stream || !openStream('r')) return false;
     stream->seek(offsetof(systemConfigData,signature));
     for (int i=0;i<sizeof(systemConfigData::signature);i++)
        if (stream->read()!=EEPROM_signature[i])
                      {
                       stream->close();  
                       return false;
                       } 
    stream->close();                 
    return true;                   
}; 


  bool             systemConfig::getMAC()
 { 
    if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,mac));

    bool isMacValid = false; 
     for (short i = 0; i < 6; i++) {
        mac[i] = stream->read();
        if ((mac[i] != 0) && (mac[i] != 0xff)) isMacValid = true;
    }
   stream->close();  
   return isMacValid;
 }
 
  bool             systemConfig::setMAC(macAddress& _mac)
 {
   if (!stream || !isValidSysConf()) return false;    
   openStream('r'); //was 'a'
   stream->seek(offsetof(systemConfigData,mac));
   stream->write ((const uint8_t *)&_mac,sizeof(_mac));
   memcpy(mac, _mac, sizeof(mac));
   stream->close();
  return true;
 }

  char *             systemConfig::getMQTTpwd(char * buffer, uint16_t bufLen)
 {
    if (!stream || !isValidSysConf()) return NULL;
    openStream('r');
    stream->seek(offsetof(systemConfigData,MQTTpwd));   
    short bytes=stream->readBytesUntil(0,buffer,bufLen-1);
    stream->close(); 

    if (bytes) 
            {
            buffer[bytes]=0;  
            return buffer;
            }
    return NULL;
 }
 
 bool             systemConfig::setMQTTpwd(char * pwd)
 {
    if (!stream || !isValidSysConf() || (strlen(pwd)>=sizeof(systemConfigData::MQTTpwd))) return false;
    openStream('r'); 
    stream->seek(offsetof(systemConfigData,MQTTpwd));   
    stream->print(pwd); 
    int bytes = stream->write((uint8_t)'\0');
    stream->close();  
    return bytes;
 }


  char *             systemConfig::getOTApwd(char * buffer, uint16_t bufLen)
 {
    if (!stream || !isValidSysConf()) return NULL; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,OTApwd));   
    short bytes=stream->readBytesUntil(0,buffer,bufLen-1);
    stream->close(); 
    if (bytes) 
            {
            buffer[bytes]=0;  
            return buffer;
            }
    return NULL;
 }
 
 bool             systemConfig::setOTApwd(char * pwd)
 {
     if (!stream || !isValidSysConf() || (strlen(pwd)>=sizeof(systemConfigData::OTApwd))) return false; 
    openStream('r'); 
    stream->seek(offsetof(systemConfigData,OTApwd));   
    stream->print(pwd);   
    int bytes = stream->write((uint8_t)'\0');
    stream->close();  
    return bytes;
 }
 

  char *          systemConfig::getServer(char * buffer, uint16_t bufLen)
 {
  if (!stream || !isValidSysConf()) return NULL; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,configURL));   
    short bytes=stream->readBytesUntil(0,buffer,bufLen-1);
    stream->close(); 
    if (bytes) 
            {
            buffer[bytes]=0;  
            return buffer;
            }
    return NULL;
 }
 
uint16_t systemConfig::readPortal(flashstr &server)
{
    if (!getServer(server, sizeof(server))) {
        static const char fallback[] PROGMEM = CONFIG_SERVER;
        static_assert(sizeof(fallback) <= sizeof(server), "CONFIG_SERVER too long for LHC3");
        strcpy_P(server, fallback);
    }
    return provisioning::serverPort(server);
}

 bool             systemConfig::setServer(char* url)
 {
    if (!provisioning::serverPort(url) || !isValidSysConf() || !openStream('r')) return false;
    stream->seek(offsetof(systemConfigData,configURL));
    stream->clearWriteError();
    const size_t bytes = strlen(url) + 1;
    const size_t written = stream->write((const uint8_t *)url, bytes);
    stream->close();
    return written == bytes && !stream->getWriteError();
 }
  

bool systemConfig::readNetwork(uint8_t (&addresses)[16])
{
    static_assert(offsetof(systemConfigData, configURL) - offsetof(systemConfigData, ip)
                  == sizeof(addresses), "Unexpected LHC3 network layout");
    if (!isValidSysConf() || !openStream('r')) return false;
    stream->seek(offsetof(systemConfigData, ip));
    const size_t n = stream->readBytes((char *)addresses, sizeof(addresses));
    stream->close();
    return n == sizeof(addresses);
}

 bool             systemConfig::getIP(IPAddress& ip)
 {
    uint32_t addr;
    if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,ip));   
    stream->readBytes((uint8_t *) &addr,4);
    ip=addr;
    stream->close(); 
    return (ip[0] && ((ip[0] != 0xff) || (ip[1] != 0xff) || (ip[2] != 0xff) || (ip[3] != 0xff)));
 }
 
 bool             systemConfig::getMask(IPAddress& mask)
 {
     uint32_t addr;
    if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,mask));   
    stream->readBytes((uint8_t *) &addr,4);
    mask=addr;
    stream->close(); 
    return (mask[0] && ((mask[0] != 0xff) || (mask[1] != 0xff) || (mask[2] != 0xff) || (mask[3] != 0xff)));
 }
 
 bool             systemConfig::getDNS(IPAddress& dns)
 {   uint32_t addr;
    if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,dns));   
    stream->readBytes((uint8_t *) &addr,4);
    dns = addr;
    stream->close(); 
    return (dns[0] && ((dns[0] != 0xff) || (dns[1] != 0xff) || (dns[2] != 0xff) || (dns[3] != 0xff)));
 }
 
 bool             systemConfig::getGW(IPAddress& gw)
 {   uint32_t addr;
    if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,gw));   
    stream->readBytes((uint8_t *) &addr,4);
    gw=addr;
    stream->close(); 
    return (gw[0] && ((gw[0] != 0xff) || (gw[1] != 0xff) || (gw[2] != 0xff) || (gw[3] != 0xff)));  
}
 

 bool             systemConfig::setIP(IPAddress& ip)
 {  uint32_t addr=ip;
  if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,ip));
    int bytes = stream->write((uint8_t *) &addr, 4);
    stream->close();  
    return bytes;      
 }
 
 bool             systemConfig::setMask(IPAddress& mask)
 {  uint32_t addr = mask;
  if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,mask));   
    int bytes = stream->write((uint8_t *) &addr, 4);
    stream->close();  
    return bytes;    
 }
 
 bool             systemConfig::setDNS(IPAddress& dns)
 {  uint32_t addr = dns;
  if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,dns));   
    int bytes = stream->write((uint8_t *) &addr, 4);
    stream->close();  
    return bytes;   

 }
 
 bool             systemConfig::setGW(IPAddress& gw)
 { uint32_t addr = gw;
  if (!stream || !isValidSysConf()) return false; 
    openStream('r');
    stream->seek(offsetof(systemConfigData,gw));   
    int bytes = stream->write((uint8_t *) &addr, 4);
    stream->close();  
    return bytes;   
 }
 

 bool             systemConfig::clear()
 {
    if (!stream || !openStream('w')) return false;
    stream->clearWriteError();
#ifdef LH_CONFIG_PAGES
    // Flash can only be programmed forwards. Publish the entire default
    // record in one pass, without revisiting the signature or the flags.
    systemConfigFlags flags = {};
    flags.serialDebugLevel = flags.udpDebugLevel = 7;
    const unsigned offset = offsetof(systemConfigData, configFlags);
    for (unsigned i = 0; i < stream->getSize(); ++i) {
        uint8_t byte = 0;
        if (i < EEPROM_SIGNATURE_LENGTH) byte = EEPROM_signature[i];
        if (i >= offset && i < offset + sizeof(flags))
            byte = reinterpret_cast<const uint8_t *>(&flags)[i - offset];
        if (!stream->write(byte)) break;
    }
    stream->close();
    return !stream->getWriteError();
#else
    stream->seek(0);
     for (unsigned int i = 0; i < stream->getSize(); i++) {
        stream->write((uint8_t)'\0');
    }
     stream->seek(offsetof(systemConfigData,signature));
     for (unsigned int i=0;i<sizeof(systemConfigData::signature);i++)
        stream->write(EEPROM_signature[i]);
    stream->close();
    if (stream->getWriteError()) return false;
    systemConfigFlags flags = {};
    flags.serialDebugLevel = flags.udpDebugLevel = 7;
    return setConfigFlags(flags);
#endif
 }
 
systemConfigFlags systemConfig::getConfigFlags()
{   
   systemConfigFlags flags;
   flags.configFlags32bit=0;
   flags.serialDebugLevel=7;
   flags.udpDebugLevel=7;
   
    if (stream && isValidSysConf()) 
    { 
      openStream('r');
      stream->seek(offsetof(systemConfigData,configFlags));  
      stream->readBytes((uint8_t *) &flags,sizeof (flags));
      stream->close();
    } 
    return flags;

}

bool systemConfig::setConfigFlags(systemConfigFlags flags)
{
    if (!isValidSysConf() || !openStream('r')) return false;
    stream->clearWriteError();
    stream->seek(offsetof(systemConfigData,configFlags));   

    int bytes = stream->write((uint8_t *) &flags, sizeof (flags));
    stream->close();  
    return bytes == sizeof(flags) && !stream->getWriteError();
}

 bool             systemConfig::getSaveSuccedConfig()
 {
  systemConfigFlags flags = getConfigFlags();
  return !flags.notSaveSuccedConfig;
 }

  bool             systemConfig::setSaveSuccedConfig(bool flag)
 {
  systemConfigFlags flags = getConfigFlags();
  flags.notSaveSuccedConfig=!flag;   
  return setConfigFlags(flags);
 }

bool             systemConfig::getDHCPfallback()
{
  systemConfigFlags flags = getConfigFlags();
  return flags.dhcpFallback;
}

bool             systemConfig::setDHCPfallback(bool flag)
 {
  systemConfigFlags flags = getConfigFlags();
  flags.dhcpFallback=flag;   
  return setConfigFlags(flags);
 } 

bool             systemConfig::getLoadHTTPConfig()
{
  systemConfigFlags flags = getConfigFlags();
  return !flags.notGetConfigFromHTTP;
}

bool             systemConfig::setLoadHTTPConfig(bool load)
{
  systemConfigFlags flags = getConfigFlags();
  flags.notGetConfigFromHTTP=!load;   
  return setConfigFlags(flags);
}

 
bool             systemConfig::setSerialDebuglevel(short level)
{
  systemConfigFlags flags = getConfigFlags();
  flags.serialDebugLevel=level;   
  return setConfigFlags(flags);
}

bool             systemConfig::setUdpDebuglevel(short level)
{
  systemConfigFlags flags = getConfigFlags();
  flags.udpDebugLevel=level;   
  return setConfigFlags(flags);
}


uint8_t           systemConfig::getSerialDebuglevel()
{
  systemConfigFlags flags = getConfigFlags();
  return flags.serialDebugLevel;   
}

uint8_t           systemConfig::getUdpDebuglevel()
{
  systemConfigFlags flags = getConfigFlags();
  return flags.udpDebugLevel;    
}

bool systemConfig::setETAG(const char *etag)
{
    return provisioning::parseTag(etag, currentConfigETAG);
}

// An interrupted in-place write must never inherit the old file's validator.
bool systemConfig::beginConfigWrite()
{
#ifdef LH_CONFIG_PAGES
    if (!stream || !isValidSysConf()) return false;
#else
    if (!saveETAG("\1")) return false;
#endif
    parseOffset = 0;
    stored = StoredConfig::Invalid;
    stream->clearWriteError();
    return stream->openConfig('w');
}

bool systemConfig::finishConfigWrite(const char *tag, bool complete)
{
#ifdef LH_CONFIG_PAGES
    if (!stream->finishConfig(tag, complete)) return false;
#else
    stream->close();
    if (!complete || stream->getWriteError() || !saveETAG(tag)) return false;
#endif
    stored = StoredConfig::Present;
    return true;
}

#ifdef OTA_ENABLE
uint16_t systemConfig::pushConfig(Stream &body, long length)
{
    if (length < 2) return 400;
    if (length > (long)configCapacity()) return 413;
    provisioning::PushRevision rev;
    uint8_t buf[32];
    bool started = false;
    while (length > 0) {
        wdt_res();
        const size_t n = length > (long)sizeof(buf) ? sizeof(buf) : (size_t)length;
        if (body.readBytes((char *)buf, n) != n) {
            if (started) stream->close();
            return 400;
        }
        if (!started) {
            if (buf[0] != '{') return 400;
            if (!beginConfigWrite()) return 500;
            started = true;
        }
        for (size_t i = 0; i < n; ++i) {
            if (!stream->write(buf[i])) {
                stream->close();
                return 500;
            }
            rev.add(buf[i]);
        }
        length -= n;
    }
    flashstr tag;
    rev.format(tag);
    if (!finishConfigWrite(tag, true) || !setLoadHTTPConfig(false)) return 500;
    return 200;
}
#endif

bool systemConfig::saveETAG(const char *etag)
{
    const size_t bytes = strlen(etag) + 1;
    if (bytes > sizeof(flashstr) || !isValidSysConf() || !openStream('r')) return false;
    stream->seek(offsetof(systemConfigData, ETAG));
    stream->clearWriteError();
    const size_t written = stream->write((const uint8_t *)etag, bytes);
    stream->close();
    return written == bytes && !stream->getWriteError();
}

bool systemConfig::readETAG(flashstr &etag)
{
    etag[0] = 0;
#ifdef LH_CONFIG_PAGES
    return stream && stream->readConfigTag(etag);
#else
    if (!isValidSysConf() || !openStream('r')) return false;
    stream->seek(offsetof(systemConfigData, ETAG));
    size_t i = 0;
    for (; i < sizeof(etag); ++i) {
        int c = stream->read();
        if (c <= 0 || !provisioning::tokenChar(c)) {
            stream->close();
            if (c != 0) etag[0] = 0;
            else etag[i] = 0;
            // Legacy tags outside the supported alphabet must not prevent
            // booting an otherwise valid config. Only 0x01 marks a torn write.
            return c >= 0 && !(i == 0 && c == 1);
        }
        etag[i] = c;
    }
    stream->close();
    etag[0] = 0;
    return true; // legacy unterminated field: reload without a validator
#endif
}
