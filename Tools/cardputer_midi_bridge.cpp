#include <CoreMIDI/CoreMIDI.h>
#include <CoreFoundation/CoreFoundation.h>
#include <termios.h>
#include <fcntl.h>
#include <unistd.h>
#include <signal.h>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <vector>
#include <string>
#include <cerrno>
static volatile sig_atomic_t running=1;
static int serialFD=-1;static std::mutex outputLock;
static void stop(int){running=0;}
static bool send(unsigned s,unsigned a=0,unsigned b=0){
 unsigned char frame[]={0xf5,(unsigned char)s,(unsigned char)a,(unsigned char)b,(unsigned char)((s^a^b)&127)};
 std::lock_guard<std::mutex> lock(outputLock);
 for(unsigned n=0;n<5;){ssize_t wrote=write(serialFD,frame+n,5-n);if(wrote>0)n+=wrote;else if(errno!=EINTR){running=0;return false;}}
 return true;
}
struct Source {MIDIEndpointRef endpoint;unsigned status=0,count=0;unsigned char data[2]{};bool sysex=false;};
static void receive(const MIDIPacketList* list,void*,void* context){
 auto& state=*static_cast<Source*>(context);auto packet=&list->packet[0];
 for(unsigned p=0;p<list->numPackets;p++,packet=MIDIPacketNext(packet))for(unsigned i=0;i<packet->length;i++){
  unsigned v=packet->data[i];
  if(v>=0xf8){if(v==0xfa||v==0xfb||v==0xfc)send(v);continue;}
  if(v&128){state.count=0;if(v==0xf0){state.sysex=true;state.status=0;}else if(v==0xf7){state.sysex=false;}else {state.sysex=false;state.status=v<0xf0?v:0;}continue;}
  if(state.sysex||!state.status)continue;
  state.data[state.count++]=v;unsigned kind=state.status&0xf0;unsigned length=(kind==0xc0||kind==0xd0)?1:2;
  if(state.count==length){if(kind==0x80||kind==0x90||kind==0xb0)send(state.status,state.data[0],length==2?state.data[1]:0);state.count=0;}
 }
}
static std::string name(MIDIObjectRef object){CFStringRef text=nullptr;char buffer[256]{};if(MIDIObjectGetStringProperty(object,kMIDIPropertyDisplayName,&text)==noErr&&text){CFStringGetCString(text,buffer,sizeof(buffer),kCFStringEncodingUTF8);CFRelease(text);}return buffer;}
int main(int argc,char**argv){
 if(argc<2){fprintf(stderr,"Usage: %s --list | SERIAL_PORT SOURCE_NAME\n",argv[0]);return 1;}
 MIDIClientRef client=0; if(MIDIClientCreate(CFSTR("ESPatcher Cardputer Bridge"),nullptr,nullptr,&client)!=noErr)return 1;
 if(!strcmp(argv[1],"--list")){for(unsigned i=0;i<MIDIGetNumberOfSources();i++)printf("%s\n",name(MIDIGetSource(i)).c_str());MIDIClientDispose(client);return 0;}
 if(argc!=3)return 1;
 std::vector<Source> sources;for(unsigned i=0;i<MIDIGetNumberOfSources();i++){auto endpoint=MIDIGetSource(i);if(name(endpoint).find(argv[2])!=std::string::npos)sources.push_back({endpoint});}
 if(sources.empty()){fprintf(stderr,"No MIDI source matches '%s'; connect it and run --list.\n",argv[2]);return 1;}
 serialFD=open(argv[1],O_RDWR|O_NOCTTY);if(serialFD<0){perror("Open Cardputer");return 1;}
 termios settings{};if(tcgetattr(serialFD,&settings)<0){perror("Serial settings");return 1;}cfmakeraw(&settings);cfsetspeed(&settings,B115200);settings.c_cflag|=CLOCAL|CREAD;settings.c_cc[VMIN]=0;settings.c_cc[VTIME]=1;if(tcsetattr(serialFD,TCSANOW,&settings)<0)return 1;
 MIDIPortRef port=0;if(MIDIInputPortCreate(client,CFSTR("Controller input"),receive,nullptr,&port)!=noErr)return 1;
 for(auto& source:sources){auto result=MIDIPortConnectSource(port,source.endpoint,&source);if(result!=noErr){fprintf(stderr,"Connect failed: %d\n",int(result));return 1;}printf("Routing %s -> %s\n",name(source.endpoint).c_str(),argv[1]);}
 signal(SIGINT,stop);signal(SIGTERM,stop);send(0xb0,123,0);
 unsigned tick=0;while(running){char buffer[1024];auto n=read(serialFD,buffer,sizeof(buffer));if(n>0){fwrite(buffer,1,n,stdout);fflush(stdout);}if(++tick%4==0){send(0xf8);for(auto& source:sources){SInt32 offline=0;if(MIDIObjectGetIntegerProperty(source.endpoint,kMIDIPropertyOffline,&offline)!=noErr||offline){fprintf(stderr,"Controller disconnected.\n");running=0;}}}usleep(20000);}
 MIDIPortDispose(port);send(0xb0,123,0);close(serialFD);MIDIClientDispose(client);return 0;
}
