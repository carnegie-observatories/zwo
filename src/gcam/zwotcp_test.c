/* ----------------------------------------------------------------
 *
 * zwotcp_test.c -- bench for the zwotcp.c receive cycle
 *
 * Runs the real client cycle (zwo_open, zwo_setup, run_cycle) against
 * a zwoserver: src/py/zwo_emulator.py with --stall-every holds back
 * the second half of every Nth frame for --stall seconds, past the
 * client's 2 s gap ("incomplete frame from ..."). The rest of that
 * frame then arrives where the client expects the next reply; the
 * cycle has to get back in step instead of reading pixels as replies
 * ("err=1013", "bad line", "PANIC: no frame available for writing").
 *
 *   cd src/gcam
 *   uv run --with numpy python -I ../py/zwo_emulator.py -p 52399 \
 *       --stall-every 15 --stall 3 &
 *   make zwotcp_test && ./zwotcp_test 127.0.0.1 52399 30
 *
 * Prints one line per check and exits 1 if any failed.
 *
 * 2026-12-02  first version
 *
 * ---------------------------------------------------------------- */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>

#include "zwogcam.h"
#include "zwotcp.h"
#include "utils.h"

static int nchk=0,nfail=0;
static int npanic=0,nincomplete=0,nresync=0;

/* ---------------------------------------------------------------- */

static void check(int ok,const char* what)
{
  nchk++;
  if (!ok) nfail++;
  printf("%s - %s\n",(ok) ? "ok  " : "FAIL",what);
}

/* gcamzwo's message() writes the log and the window; here stdout */

void message(const void* self,const char* text,int flags)
{
  if (strstr(text,"PANIC"))      npanic++;
  if (strstr(text,"incomplete")) nincomplete++;
  if (strstr(text,"resync"))     nresync++;
  printf("       msg: %s\n",text);
  fflush(stdout);
}

/* ---------------------------------------------------------------- */

int main(int argc,char** argv)
{
  const char* host = (argc > 1) ? argv[1] : "127.0.0.1";
  int  port    = (argc > 2) ? atoi(argv[2]) : 52399;
  int  seconds = (argc > 3) ? atoi(argv[3]) : 30;
  int  err,frames=0,late=0;
  char what[128];

  ZwoStruct *zwo = zwo_create(host,port);
  err = zwo_open(zwo);
  snprintf(what,sizeof(what),"connect and open %s:%d",host,port);
  check(!err,what);
  if (err) return 1;

  zwo->expTime = 0.05;                 /* sent by zwo_setup */
  err = zwo_setup(zwo,256,1,0,0);
  check(!err,"setup 256x256");
  if (!err) err = zwo_cycle_start(zwo);
  check(!err,"start the cycle");
  if (err) return 1;

  u_int  last=0;
  double t0=walltime(0),tlast=t0,gap=0;
  while (walltime(0)-t0 < seconds) {
    ZwoFrame *frame = zwo_frame4reading(zwo,last);
    if (frame) { double t=walltime(0);
      last = frame->seqNumber;
      zwo_frame_release(zwo,frame);
      if (t-tlast > gap) gap = t-tlast;
      tlast = t;
      frames++;
      if (t-t0 > 0.75*seconds) late++;
    }
    msleep(10);
  }
  if (walltime(0)-tlast > gap) gap = walltime(0)-tlast;  /* still open */
  zwo_cycle_stop(zwo);
  zwo_close(zwo);
  zwo_free(zwo);

  printf("       %d frames, last seq %u, longest gap %.1f s, "
         "%d incomplete, %d resyncs, %d PANICs\n",
         frames,last,gap,nincomplete,nresync,npanic);
  check(frames > 0,"frames received");
  check(nincomplete > 0,               /* the bench itself: needs */
        "a frame was held back past the 2 s gap (--stall > 2)");
  check(late > 0,"frames still arrive in the last quarter of the run");
  check(npanic == 0,"no PANIC: no frame available for writing");

  printf("%d checks, %d failed\n",nchk,nfail);

  return (nfail) ? 1 : 0;
}

/* ---------------------------------------------------------------- */
