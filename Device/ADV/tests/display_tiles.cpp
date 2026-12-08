#include "../src/DisplayTiles.hpp"
#include <cassert>
#include <vector>
#include <cstdio>
int main(){adv::DisplayTiles d;std::vector<uint16_t> f(320*240);uint16_t out[512];d.prepare(f.data());unsigned n=0;for(int i=d.next();i>=0;i=d.next()){d.copied(i);n++;}assert(n==150);d.prepare(f.data());assert(d.next()==-1);
 f[0]=7;f[239*320+319]=9;d.prepare(f.data());assert(d.next()==0);d.copy(f.data(),0,out);assert(out[0]==7);d.copied(0);assert(d.next()==149);d.copy(f.data(),149,out);assert(out[511]==9);d.copied(149);assert(d.next()==-1);
 // A prepared-but-unsent frame must never be considered transmitted.
 f[16*320+32]=11;d.prepare(f.data());assert(d.next()==11);d.prepare(f.data());assert(d.next()==11);d.copied(11);d.prepare(f.data());assert(d.next()==-1);
 puts("PASS: initial full paint, unchanged skip, tile boundaries, immutable transfer history");}
