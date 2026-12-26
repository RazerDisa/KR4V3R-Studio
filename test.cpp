#include "audio.hpp"
#include <cassert>
#include <cmath>
using namespace studio;
int main() {
    Stereo samples[] = {{1,-1},{1,-1}};
    Stereo h[2]{}, l[2]{}, r[2]{};
    Outputs out{h,l,r};
    Strip song(music), bell(alerts);
    song.mix(samples,out,2,music);
    assert(h[0].left == .15f && l[0].right == -.60f && r[0].left == 0);
    bell.mix(samples,out,2,alerts);
    assert(std::abs(h[1].left-.4f)<1e-6 && l[1].left>1 && r[1].right==0);
    finish(out,2);
    assert(l[1].left==1 && l[1].right==-1);
    for(auto bus : out) bus[0]=bus[1]={};
    song.mix(samples,out,0,{1,1,1});
    song.mix(samples,out,2,{0,.60f,0});
    assert(h[0].left==.075f && h[1].left==0);
    for(int i=0;i<2;++i)
        assert(l[i].left==.60f && l[i].right==-.60f && r[i].left==0);
    for(auto bus : out) bus[0]=bus[1]={};
    song.mix(samples,out,2,{-1,0,2});
    assert(h[1].left==0 && l[1].right==0 && r[1].right==-1);
}
