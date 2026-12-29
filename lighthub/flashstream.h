#pragma once
//#ifndef _FLASHSTREAM_H_
//#define _FLASHSTREAM_H_



#include <Stream.h>
#include <Arduino.h>
#ifdef LH_CONFIG_PAGES
#include "flashdevice.h"
#include "pagedflash.h"
#include "systemconfigdata.h"
#endif
#ifdef OTA_ENABLE
// Use the very same stream interface as the ArduinoOTA file handler.
#include <seekablestream.h>
#else
#include "seekablestream_noota.h"
#endif
//#include "config.h"

#if defined(FS_STORAGE)
#include <FS.h>
#if defined ARDUINO_ARCH_ESP32
#include <SPIFFS.h>
#endif
#endif

#define FN_CONFIG_JSON 1
#define FN_CONFIG_BIN  2

// Maximum JSON payload, excluding the system area and EEPROM terminator.
unsigned int configCapacity();


#if defined(FS_STORAGE)
class flashStream : public seekableStream
{
private:
String       filename; 
char         openedMode; 
File         fs;
public:
   flashStream():seekableStream(65535) 
            {
                openedMode='\0';
                filename = "";
            };   
   virtual int open(String _filename, char mode) override;
   bool openConfig(char mode) { return open("/config.json", mode); }
   unsigned int position() { return fs.position(); }
   virtual int available() override;             
   virtual int read() override;  
   virtual int peek() override;  
   virtual unsigned int seek  (unsigned int _pos = 0) override;    
   virtual void close() override;
   virtual void flush() override;
   virtual size_t write(uint8_t ch);              
   using Print::write; 
   virtual void putEOF() override {}; 
   virtual ~flashStream ();
};

#else
#define MAX_STREAM_SIZE 4096
class flashStream : public seekableStream 
{
protected:
unsigned int pos;  
unsigned int startPos; 
char openmode ;
#ifdef LH_CONFIG_PAGES
    pagedflash::Record<pagedflash::Device> record;
#endif

public:
#ifdef LH_CONFIG_PAGES
    bool finishConfig(const char *tag, bool complete);
    bool readConfigTag(flashstr &tag);
    // A caller can narrow a stream, never enlarge its on-flash extent.
    void setSize(unsigned int size) { if (size < streamSize) streamSize = size; }
#else
    void setSize(unsigned int _size);
#endif
    flashStream():seekableStream(MAX_STREAM_SIZE),pos(0),startPos(0),openmode('\0'){};
    int open(short fileNum, char mode='\0') ; 
    bool openConfig(char mode) { return open(FN_CONFIG_JSON, mode); }
    unsigned int position() const { return pos; }
    virtual int open(String _filename, char mode='\0') override;
    virtual unsigned int seek(unsigned int _pos = 0); 
    virtual int available() override;    
    virtual int read() ;
    virtual int peek() ; 
    virtual void flush();      
    virtual size_t write(uint8_t ch) ;       
    
    //#if defined(__SAM3X8E__)
    //virtual size_t write(const uint8_t *buffer, size_t size) override;
    //#else 
    using Print::write;//(const uint8_t *buffer, size_t size);         
    //#endif    

    void putEOF() override;

    virtual void close() override;  
};
#endif

//#endif
