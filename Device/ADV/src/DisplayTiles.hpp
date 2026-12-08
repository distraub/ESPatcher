#pragma once
#include <array>
#include <cstdint>
namespace adv {
// Fixed storage; source frame stays immutable until this transfer completes.
// Hashes describe tiles actually sent, not merely prepared.
struct DisplayTiles {
 static constexpr int width=320,height=240,tileWidth=32,tileHeight=16,columns=10,rows=15,count=150;
 std::array<uint64_t,count> sent{},pending{};std::array<bool,count> valid{};int cursor=count;
 static uint64_t hash(const uint16_t* frame,int tile){uint64_t h=14695981039346656037ull;int x=(tile%columns)*tileWidth,y=(tile/columns)*tileHeight;for(int j=0;j<tileHeight;j++)for(int i=0;i<tileWidth;i++){h^=frame[(y+j)*width+x+i];h*=1099511628211ull;}return h;}
 void prepare(const uint16_t* frame){for(int i=0;i<count;i++)pending[i]=hash(frame,i);cursor=0;}
 int next(){while(cursor<count&&valid[cursor]&&sent[cursor]==pending[cursor])cursor++;return cursor<count?cursor:-1;}
 void copied(int i){sent[i]=pending[i];valid[i]=true;cursor=i+1;}
 static void copy(const uint16_t* frame,int tile,uint16_t* out){int x=(tile%columns)*tileWidth,y=(tile/columns)*tileHeight;for(int j=0;j<tileHeight;j++)for(int i=0;i<tileWidth;i++)out[j*tileWidth+i]=frame[(y+j)*width+x+i];}
};
}
