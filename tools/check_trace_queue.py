#!/usr/bin/env python3
"""Exercise the actual nonblocking diagnostic queue, including wrap and two-thread stress."""
from pathlib import Path
import os,shutil,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1]
def main():
 cc=os.environ.get('CC') or shutil.which('cc')
 if not cc:raise RuntimeError('Host C compiler required')
 with tempfile.TemporaryDirectory(prefix='vitanum-trace-queue-') as td:
  p=Path(td);source=p/'test.c';exe=p/'test'
  source.write_text(r'''
#include <assert.h>
#include <limits.h>
#include <pthread.h>
#include <sched.h>
#include <stdio.h>
#include "trace_queue.h"
static VitanumTraceQueue q;
static _Atomic unsigned done;
static unsigned consumed;
static void *reader(void *unused) {
 (void)unused; unsigned last=0, have=0;
 for (;;) {
  VitanumTraceLine line;
  if (VitanumTraceQueue_Pop(&q,&line)) {
   unsigned sequence,check; assert(sscanf(line.text,"%u:%u",&sequence,&check)==2);
   assert(check==(sequence^0x5a5a5a5au)); assert(line.stream==sequence%2);
   if(have){assert(sequence>last);} last=sequence;have=1;++consumed;
  } else if (atomic_load_explicit(&done,memory_order_acquire)) {
   if(atomic_load(&q.readIndex)==atomic_load(&q.writeIndex))break;
  } else sched_yield();
 }
 return NULL;
}
int main(void) {
 atomic_store(&q.writeIndex,UINT_MAX-8u);atomic_store(&q.readIndex,UINT_MAX-8u);
 for(unsigned i=0;i<32;++i){char text[32];snprintf(text,sizeof(text),"%u",i);assert(VitanumTraceQueue_Push(&q,i%2,text));}
 assert(!VitanumTraceQueue_Push(&q,0,"overflow"));assert(atomic_load(&q.dropped)==1);
 for(unsigned i=0;i<32;++i){VitanumTraceLine line;assert(VitanumTraceQueue_Pop(&q,&line));unsigned value;assert(sscanf(line.text,"%u",&value)==1&&value==i&&line.stream==i%2);}
 VitanumTraceLine line;assert(!VitanumTraceQueue_Pop(&q,&line));
 char longText[600];memset(longText,'X',sizeof(longText));longText[599]=0;
 assert(VitanumTraceQueue_Push(&q,7,longText));assert(VitanumTraceQueue_Pop(&q,&line));
 assert(strlen(line.text)==383&&line.text[383]==0&&line.stream==7);
 atomic_store(&q.writeIndex,0);atomic_store(&q.readIndex,0);atomic_store(&q.dropped,0);
 pthread_t thread;assert(!pthread_create(&thread,NULL,reader,NULL));
 const unsigned count=200000;
 for(unsigned i=0;i<count;++i){char text[64];snprintf(text,sizeof(text),"%u:%u",i,i^0x5a5a5a5au);VitanumTraceQueue_Push(&q,i%2,text);}
 atomic_store_explicit(&done,1,memory_order_release);assert(!pthread_join(thread,NULL));
 unsigned dropped=atomic_load(&q.dropped);assert(consumed>0&&consumed+dropped==count);
 printf("Queue passed: full/empty, unsigned wrap, truncation, stream routing; %u ordered intact records + %u reported drops = %u stress records.\n",consumed,dropped,count);
 return 0;
}
''')
  subprocess.run([cc,'-std=c11','-O2','-Wall','-Wextra','-Werror','-pthread','-I',str(ROOT/'runtime/platform'),str(source),'-o',str(exe)],check=True)
  subprocess.run([str(exe)],check=True,timeout=30)
if __name__=='__main__':main()
