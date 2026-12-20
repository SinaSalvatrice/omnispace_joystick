#include <assert.h>
#include <stdio.h>
#include "../keyboards/handwired/omnispace/keymaps/default/axis.h"
int main(void) {
    axis_cfg_t a={150,500,900,20,100,0,{0,3}};
    assert(axis_valid(a));
    assert(scale_axis(a,500)==0);
    assert(scale_axis(a,480)==0);
    assert(scale_axis(a,520)==0);
    assert(scale_axis(a,150)==-2047);
    assert(scale_axis(a,900)==2047);
    assert(scale_axis(a,0)==-2047);
    assert(scale_axis(a,1023)==2047);
    int last=-2047;
    for(int x=0;x<=1023;x++){int y=scale_axis(a,x);assert(y>=last);last=y;}
    a.invert=1; assert(scale_axis(a,900)==-2047);
    a.invert=0; a.gain=50; assert(scale_axis(a,900)==1023);
    a.gain=300; assert(scale_axis(a,900)==2047);
    a.high=a.center; assert(!axis_valid(a)); assert(scale_axis(a,900)==0);
    puts("Axis tests passed.");
}
