// Single in-place buffer, guards before and after. The Python test decodes
// these files with the same reader the console tooling uses.
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "../include/devshot.h"

int main(int argc,char **argv)
{
    assert(argc==6);
    unsigned w=std::atoi(argv[1]), h=std::atoi(argv[2]);
    assert(w>0 && w<=960 && h>0 && h<=544);
    const unsigned bytes = 4*w*h;
    std::vector<uint8_t> pixels(16+bytes+SHOT_OVERHEAD+16,0xab);
    uint8_t *out=pixels.data()+16;
    uint8_t *data=out+SHOT_PREFIX;
    FILE *input=std::fopen(argv[4],"rb");
    assert(input && fread(data,1,bytes,input)==bytes);
    std::fclose(input);
    if (std::atoi(argv[3])) {
        halfFrame(data,w,h);
        w/=2;
        h/=2;
    }
    unsigned n=encodeShotQoi(out,w,h);
    assert(n<=4*w*h+22);
    for (int i=0;i<16;i++) {
        assert(pixels[i]==0xab);
        assert(pixels[pixels.size()-i-1]==0xab);
    }
    FILE *output=std::fopen(argv[5],"wb");
    assert(output && fwrite(out,1,n,output)==n);
    std::fclose(output);
}
