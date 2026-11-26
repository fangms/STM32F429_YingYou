#include "ntc_temperature.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>

int main(int argc, char **argv)
{
  assert(argc==2);
  FILE *vectors=fopen(argv[1],"r");assert(vectors!=NULL);
  unsigned raw, expected, count=0u;
  int temperature, previous=INT_MAX;
  while(fscanf(vectors,"%u,%u,%d",&raw,&expected,&temperature)==3) {
    assert(raw==count++);
    int32_t value=12345;
    assert((unsigned)NTC_Convert((uint16_t)raw,0,&value)==expected);
    assert(value==temperature);
    if(expected==0u){assert(value<=previous);previous=value;}
    const int16_t offsets[]={12,-12,INT16_MIN,INT16_MAX};
    for(unsigned i=0u;i<sizeof offsets/sizeof offsets[0];++i){
      value=12345;
      assert((unsigned)NTC_Convert((uint16_t)raw,offsets[i],&value)==expected);
      assert(value==(expected==0u?temperature+offsets[i]:0));
    }
  }
  assert(feof(vectors)&&count==4096u&&fclose(vectors)==0);
  for(unsigned invalid=4096u;invalid<=65535u;++invalid){
    int32_t value=12345;
    assert(NTC_Convert((uint16_t)invalid,12,&value)==NTC_RESULT_RANGE&&value==0);
  }
  assert(NTC_Convert(3716u,0,NULL)==NTC_RESULT_RANGE);
  int32_t value=0;
  assert(NTC_Convert(3738u,0,&value)==NTC_RESULT_OK&&value==235);
  assert(NTC_Convert(3487u,0,&value)==NTC_RESULT_OK&&value==375);
  assert(NTC_Convert(3727u,0,&value)==NTC_RESULT_OK&&value==243);
  assert(NTC_Convert(3727u,-12,&value)==NTC_RESULT_OK&&value==231);
  puts("PASS NTC: full 12-bit rational reference, 23.5C knot, nonuniform interpolation, signed rounding, monotonicity, +/- offsets, endpoint guards, all invalid uint16 and null output");
  return 0;
}
