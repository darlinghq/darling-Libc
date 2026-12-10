// Copyright (C) 2026 Lubos Dolezel
// backtrace_async() inside a Swift async context (x86_64 and arm64 frame records [AsyncContext, FP|(1<<60), LR]; this test builds one
// by hand on x86_64): it reports the resumption addresses of the async activations, each plus 1, and the id of the current task
// (the Swift runtime keeps the task in thread-specific key 103, with the 32-bit task id 36 bytes into it); backtrace() walks on
// through such a frame; outside an async context the task id is 0. On other architectures it checks the plain case only.
//   clang -o /tmp/backtrace-async-context darling/tests/backtrace-async-context.c   (run inside Darling)
// Exits non-zero on failure.
#include <execinfo.h>
#include <pthread.h>
#include <stdio.h>
#include <stdint.h>
#include <stddef.h>
extern size_t backtrace_async(void**,size_t,uint32_t*);
#if __x86_64__
static uint64_t ctx2[2] = { 0, 0xBBBB }, ctx1[2] = { (uint64_t)ctx2, 0xAAAA };
uint64_t fake_ctx = (uint64_t)ctx1;
static uint64_t task[16];
__attribute__((noinline)) long do_bt(void **buf, size_t n, uint32_t *tid, int mode) {
  long r = mode ? (long)backtrace_async(buf, n, tid) : (long)backtrace(buf, (int)n);
  __asm__ volatile("");
  return r;
}
long tagged(void **buf, size_t n, uint32_t *tid, int mode);
__asm__(".text\n.globl _tagged\n_tagged:\n"
  "  movq %rbp,%rax\n  btsq $60,%rax\n  pushq %rax\n  movq %rsp,%rbp\n  pushq _fake_ctx(%rip)\n  subq $8,%rsp\n"
  "  call _do_bt\n"
  "  addq $8,%rsp\n  movq (%rbp),%rcx\n  btrq $60,%rcx\n  movq %rbp,%rsp\n  addq $8,%rsp\n  movq %rcx,%rbp\n  ret\n");
int main(void){
  int fail=0; void *b[64]; uint32_t tid=0;
  ((uint32_t*)((char*)task+36))[0]=42;
  int rc=pthread_setspecific(103,task); printf("setspecific rc=%d\n",rc);
  long plain=do_bt(b,64,&tid,0); printf("plain frames=%ld\n",plain);
  long viaTag0=tagged(b,64,&tid,0); printf("plain through a tagged frame: frames=%ld\n",viaTag0);
  if(viaTag0<plain-1){ printf("note: plain backtrace stops at the tagged frame\n"); fail++; }
  void *c[64]; tid=0; long a=tagged(c,64,&tid,1); printf("async frames=%ld task_id=%u\n",a,tid);
  int s1=0,s2=0; for(long i=0;i<a;i++){ if(c[i]==(void*)0xAAAB) s1=1; if(c[i]==(void*)0xBBBC) s2=1; }
  printf("resume addrs (+1) seen: %d %d\n",s1,s2);
  if(tid!=42||!s1||!s2) fail++;
  tid=7; long n=do_bt(c,64,&tid,1); printf("outside async: frames=%ld task_id=%u\n",n,tid); if(tid!=0) fail++;
  printf("%s\n",fail?"FAIL":"PASS"); return fail; }
#else
int main(void){ void*b[8]; uint32_t t=5; size_t n=backtrace_async(b,8,&t); printf("frames=%zu task_id=%u\nPASS\n",n,t); return t!=0; }
#endif
