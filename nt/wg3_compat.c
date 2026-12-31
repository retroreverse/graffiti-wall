/* Worldgroup 3.x NT compatibility wrappers for MajorBBS 6.2 / WG2 DOS modules. */
#include "gcomm.h"
#include "majorbbs.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Open a Btrieve database through the WG3 NT DFA layer. */
DFAFILE *opnbtv(char *fn, int sz) { return dfaOpen(fn, sz, NULL); }
/* Select the DFA block for subsequent Btrieve operations. */
void setbtv(DFAFILE *fp) { dfaSetBlk(fp); }
/* Restore the previously selected DFA block. */
void rstbtv(void) { dfaRstBlk(); }
/* Close the DFA block that backs an open Btrieve file. */
void clsbtv(DFAFILE *fp) { dfaClose(fp); }
/* Insert a new fixed-length record through DFA. */
void insbtv(void *buf) { dfaInsert(buf); }
/* Update the current DFA record from the supplied buffer. */
void updbtv(void *buf) { dfaUpdate(buf); }
/* Delete the current record through DFA. */
void delbtv(void) { dfaDelete(); }
/* Position the DFA cursor equal to the key without copying a record. */
int qeqbtv(void *key, int knum) { return dfaQueryEQ(key, knum); }
/* Try to fetch an exact key match into the caller's buffer. */
int acqbtv(void *buf, void *key, int knum) { return dfaAcqEQ(buf, key, knum); }
/* Try to read the record at or above the key through DFA. */
int agebtv(void *buf, void *key, int knum) { return dfaAcqGE(buf, key, knum); }
/* Try to read the record above the key through DFA. */
int agtbtv(void *buf, void *key, int knum) { return dfaAcqGT(buf, key, knum); }
/* Try to read the record at or below the key through DFA. */
int alebtv(void *buf, void *key, int knum) { return dfaAcqLE(buf, key, knum); }

#ifdef __cplusplus
}
#endif
