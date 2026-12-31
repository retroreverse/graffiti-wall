/*
 * CHRWALL.C - Cheersoft Graffiti Wall v1.3 for The Major BBS 6.2x (DOS).
 *
 * Users leave one-line messages on a shared wall and read them back.
 * CHRWALL.DAT holds the wall, CHRWALLU.DAT how far each user has read.
 * HANDOFF.md records the toolchain and the byte-identical rebuild contract.
 */

#include "gcomm.h"
#include "majorbbs.h"

#include "chrwall.h"               /* message numbers, from CHRWALL.MSG    */

#define VERSION  "v1.3"
#define KEYSZ    15                /* size of a wall record key            */
#define KEYFMT   "%14s"            /* key format: number, right-justified  */
#define TXTSIZ   80                /* size of a wall message               */
#define MINLEN   10                /* shortest message accepted            */
#define MAXLEN   (TXTSIZ-1)        /* longest message accepted             */
#define CODSIZ   10                /* size of an activation code           */
#define WALSIZ   252               /* CHRWALL.DAT record length            */
#define RDRSIZ   128               /* CHRWALLU.DAT record length           */

#define SYSOPAGE 10                /* messages per page, sysop listing     */
#define USERPAGE 20                /* messages per page, user listing      */
#define NCOLORS  7                 /* ANSI colours 1-7, in rotation        */
#define KEEPMSG  99                /* messages kept by the nightly cleanup */
#define DEMOLEN  30L               /* length of the demo, in days          */
#define SHORTDEM 5L                /* same, if the demo record was deleted */
#define DEMOOVER 999999999L        /* newest-message number when expired   */

#define KICKPFN  7                 /* profanity accumulator: disconnect    */
#define SCOLDPFN 5                 /*   and: refuse with a warning         */

                                   /* user-id of the demo countdown record */
#define DEMOUID  "\1\1\1\1\1\1\1\1\1\1"

                                   /* substates (usrptr->substt)           */
#define SSENTRY  0                 /*   entering the module                */
#define SSMENU   1                 /*   at the menu                        */
#define SSWRITE  3                 /*   typing a message                   */
#define SSREAD   10                /*   user: where to start reading       */
#define SSSYSRD  11                /*   sysop: where to start reading      */
#define SSDELETE 12                /*   sysop: which message to delete     */
#define SSSYSPG  15                /*   sysop: between pages               */
#define SSPAGE   20                /*   user: between pages                */

#ifdef GCWINNT
#pragma pack(push, 1)
#endif
struct wallrec {                   /* CHRWALL.DAT record                   */
     char key[KEYSZ];              /* +0x00 message number, as text        */
     long msgno;                   /* +0x0F message number                 */
     char userid[UIDSIZ];          /* +0x13 who wrote it                   */
     char text[TXTSIZ];            /* +0x31 the message                    */
     char spare[WALSIZ-KEYSZ-sizeof(long)-UIDSIZ-TXTSIZ]; /* +0x81 unused  */
};

struct reader {                    /* CHRWALLU.DAT record                  */
     char userid[UIDSIZ];          /* +0x00 user-id, or DEMOUID            */
     long count;                   /* +0x1E last page length, or demo days */
     char spare[RDRSIZ-UIDSIZ-sizeof(long)]; /* +0x22 unused               */
};
#ifdef GCWINNT
#pragma pack(pop)
typedef char _chk_wallrec_sz[sizeof(struct wallrec) == WALSIZ ? 1 : -1];
typedef char _chk_reader_sz[sizeof(struct reader) == RDRSIZ ? 1 : -1];
#endif

struct wallusr {                   /* per-channel data                     */
     long count;                   /* +0x00 reader.count at logon          */
     long msgno;                   /* +0x04 last message shown             */
};

void EXPORT init__chrwall(void);
int  walstt(void);
void syspage(void);
void usrpage(void);
int  wrotlast(void);
int  addmsg(char *text);
int  walglo(void);
void walmcu(void);
int  wallon(void);
void walhup(void);
void walfin(void);
void gencode(void);
int  chkpfn(void);

struct module chrwall={            /* module interface block               */
     "",                           /*    description for main menu         */
     wallon,                       /*    user logon supplemental routine   */
     walstt,                       /*    input routine if selected         */
     dfsthn,                       /*    status-input routine if selected  */
     NULL,                         /*    "injoth" routine for this module  */
     NULL,                         /*    user logoff supplemental routine  */
     walhup,                       /*    hangup (lost carrier) routine     */
     walmcu,                       /*    midnight cleanup routine          */
     NULL,                         /*    delete-account routine            */
     walfin                        /*    finish-up (sys shutdown) routine  */
};

char regtab[]={                    /* digit positions and weights, gencode()*/
     7,3,0,6,
     2,5,2,3,7,4,
     2,4,2,0,5,
     0,0,4,1,1,
     3,0,6,0,
     6,2,3,6,
     4,3,
     2,0,2,
     2,6,0                        /*   the last three are never used      */
};

#ifdef GCWINNT
HMCVFILE wallmb;                   /* message file block                   */
#else
FILE *wallmb;                      /* message file block                   */
#endif
BTVFILE *wallbb;                   /* CHRWALL.DAT file block               */
BTVFILE *rdrbb;                    /* CHRWALLU.DAT file block              */
long newest;                       /* number of the newest message         */
char lastuid[UIDSIZ];              /* writer of the last message           */
char prevuid[UIDSIZ];              /* writer of the message before the last*/
char regcode[CODSIZ];              /* activation code of this system       */
char profok;                       /* profanity allowed? (PROFANE)         */
struct wallusr *wallusrs;          /* one per channel                      */
struct wallusr *wptr;              /* current user's entry in wallusrs     */
struct reader rdr;                 /* CHRWALLU.DAT record buffer           */
struct wallrec wall;               /* CHRWALL.DAT record buffer            */

/*
 * Initialize the module.
 * Open the message and data files, create the demo and first wall records if
 * missing, check the activation code and register the global commands.
 */
void EXPORT
init__chrwall(void)
{
     char actcode[CODSIZ];

     stzcpy(chrwall.descrp,gmdnam("CHRWALL.MDF"),MNMSIZ);
     register_module(&chrwall);
     wallmb=opnmsg("chrwall.mcv");
     wallbb=opnbtv("chrwall.dat",sizeof(struct wallrec));
     rdrbb=opnbtv("chrwallu.dat",sizeof(struct reader));
     wallusrs=(struct wallusr *)alczer(nterms*sizeof(struct wallusr));
     setbtv(rdrbb);
     if (!acqbtv(&rdr,DEMOUID,0)) {
          setmem(&rdr,sizeof(struct reader),0);
          strcpy(rdr.userid,DEMOUID);
          rdr.count=DEMOLEN;
          insbtv(&rdr);
     }
     rstbtv();
     setbtv(wallbb);
     if (!alebtv(&wall,"9999999",0)) {
          setmem(&wall,sizeof(struct wallrec),0);
          wall.msgno=0L;
          strcpy(wall.key,spr(KEYFMT,spr("%ld",0L)));
          insbtv(&wall);
     }
     newest=wall.msgno;
     strcpy(lastuid," ");
     rstbtv();
     profok=ynopt(PROFANE);
     strcpy(actcode,stgopt(ACTCDE));
     gencode();
     if (!sameas(regcode,actcode)) {
          if (rdr.count > 0L) {
               shocst(spr("Cheersoft Graffitti Wall Demo %s",VERSION),
                      "Call Cheersoft - 908-591-1234, to register!");
               shocst(spr("Day %d of 30",DEMOLEN+1L-rdr.count),
                      "%d days left in demo",rdr.count);
               globalcmd(walglo);
          }
          else {
               shocst(spr("CHR Graffitti Wall Demo %s",VERSION),
                      "Demo Over, call 908-591-1234 to register!");
               newest=DEMOOVER;
          }
     }
     else {
          shocst(spr("Cheersoft Graffitti Wall %s",VERSION),
                 "Thank you for registering!");
          globalcmd(walglo);
     }
}

/*
 * Handle a line of input from a user in the module.
 * Dispatch on the user's substate; return 0 to leave the module.
 */
int
walstt(void)
{
     setmbk(wallmb);
     wptr=&wallusrs[usrnum];
     switch (usrptr->substt) {
     case SSENTRY:
          btuxnf(usrnum,0,19);
          if (hasmkey(CLNKEY)) {
               prfmsg(SYSMNU);
          }
          else {
               prfmsg(WALMNU);
          }
          usrptr->substt=SSMENU;
          outprf(usrnum);
          break;
     case SSMENU:
          if (newest == DEMOOVER) {
               prfmsg(NOTREG);
               outprf(usrnum);
               return(0);
          }
          if (margc == 0) {
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               outprf(usrnum);
          }
          else if (margc == 1) {
               if (sameas(margv[0],"x")) {
                    prfmsg(WALBYE);
                    outprf(usrnum);
                    return(0);
               }
               else if (sameas(margv[0],"w")) {
                    if (wrotlast()) {
                         prfmsg(WAITNX);
                         if (hasmkey(CLNKEY)) {
                              prfmsg(SYSMNU);
                         }
                         else {
                              prfmsg(WALMNU);
                         }
                         usrptr->substt=SSMENU;
                         outprf(usrnum);
                    }
                    else {
                         prfmsg(WHATGR);
                         outprf(usrnum);
                         usrptr->substt=SSWRITE;
                    }
               }
               else if (sameas(margv[0],"r")) {
                    prfmsg(READWH);
                    outprf(usrnum);
                    usrptr->substt=SSREAD;
               }
               else if (sameas(margv[0],"s") && hasmkey(CLNKEY)) {
                    prfmsg(READWH);
                    outprf(usrnum);
                    usrptr->substt=SSSYSRD;
               }
               else if (sameas(margv[0],"d") && hasmkey(CLNKEY)) {
                    prfmsg(DELNUM);
                    outprf(usrnum);
                    usrptr->substt=SSDELETE;
               }
               else {
                    if (hasmkey(CLNKEY)) {
                         prfmsg(SYSMNU);
                    }
                    else {
                         prfmsg(WALMNU);
                    }
                    outprf(usrnum);
                    clrprf();
               }
          }
          else {
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               outprf(usrnum);
               clrprf();
          }
          break;
     case SSWRITE:
          if (inplen > MAXLEN) {
               prfmsg(GRLONG);
               prfmsg(WHATGR);
               outprf(usrnum);
          }
          else if (inplen == 0) {
               prfmsg(WHATGR);
               outprf(usrnum);
          }
          else if (inplen == 1 && sameas(margv[0],"x")) {
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               usrptr->substt=SSMENU;
               outprf(usrnum);
          }
          else if (inplen < MINLEN) {
               prfmsg(GRSHRT);
               outprf(usrnum);
               prfmsg(WHATGR);
               outprf(usrnum);
          }
          else if (!chkpfn()) {
               rstrin();
               addmsg(input);
               prfmsg(GRDONE);
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               usrptr->substt=SSMENU;
               outprf(usrnum);
          }
          else {
               prfmsg(PRFWRD);
               outprf(usrnum);
               usrptr->substt=SSMENU;
          }
          break;
     case SSREAD:
          if (sameas(margv[0],"f")) {
               prfmsg(GRHEAD);
               outprf(usrnum);
               clrprf();
               wptr->msgno=0L;
          }
          else {
               prfmsg(GRHEAD);
               outprf(usrnum);
               clrprf();
          }
          usrpage();
          prfmsg(PRSANY);
          outprf(usrnum);
          usrptr->substt=SSPAGE;
          break;
     case SSSYSRD:
          if (sameas(margv[0],"f")) {
               prfmsg(GRHEAD);
               outprf(usrnum);
               clrprf();
               wptr->msgno=0L;
          }
          else {
               prfmsg(GRHEAD);
               outprf(usrnum);
               clrprf();
          }
          syspage();
          prfmsg(PRSANY);
          outprf(usrnum);
          usrptr->substt=SSSYSPG;
          break;
     case SSDELETE:
          setbtv(wallbb);
          if (acqbtv(NULL,spr(KEYFMT,spr("%s",input)),0)) {
               delbtv();
          }
          rstbtv();
          prfmsg(OKDELD);
          outprf(usrnum);
          if (hasmkey(CLNKEY)) {
               prfmsg(SYSMNU);
          }
          else {
               prfmsg(WALMNU);
          }
          usrptr->substt=SSMENU;
          outprf(usrnum);
          break;
     case SSSYSPG:
          if (wptr->msgno >= newest) {
               usrptr->substt=SSMENU;
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               outprf(usrnum);
          }
          else if (sameas(margv[0],"x")) {
               usrptr->substt=SSMENU;
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               outprf(usrnum);
          }
          else {
               syspage();
               prfmsg(PRSANY);
               outprf(usrnum);
          }
          break;
     case SSPAGE:
          if (wptr->msgno >= newest) {
               usrptr->substt=SSMENU;
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               outprf(usrnum);
          }
          else if (sameas(margv[0],"x")) {
               usrptr->substt=SSMENU;
               if (hasmkey(CLNKEY)) {
                    prfmsg(SYSMNU);
               }
               else {
                    prfmsg(WALMNU);
               }
               outprf(usrnum);
          }
          else {
               usrpage();
               prfmsg(PRSANY);
               outprf(usrnum);
          }
                                   /* no break: the shipped code needs it */
     }
     return(1);
}

/*
 * Show the next page of the wall with authors and numbers, for the sysop.
 * Read on from wptr->msgno, advance it and update the user's reader record.
 */
void
syspage(void)
{
     int i,got;

     i=0;
     setmbk(wallmb);
     setbtv(wallbb);
     while (i < SYSOPAGE) {
          got=agtbtv(&wall,spr(KEYFMT,spr("%ld",wptr->msgno)),0);
          if (wptr->msgno == newest) {
               i=SYSOPAGE;
          }
          else {
               wptr->msgno=wall.msgno;
               if (got) {
                    prfmsg(WALLLS,wall.userid,spr("%d",wptr->msgno),wall.text);
                    outprf(usrnum);
               }
               i++;
          }
     }
     rstbtv();
     rdr.count=i-1;
     strcpy(rdr.userid,usaptr->userid);
     setbtv(rdrbb);
     if (acqbtv(NULL,usaptr->userid,0)) {
          updbtv(&rdr);
     }
     rstbtv();
}

/*
 * Show the next page of the wall in rotating colours, for a user.
 * Read on from wptr->msgno, advance it and update the user's reader record.
 */
void
usrpage(void)
{
     int i,got;

     i=0;
     setmbk(wallmb);
     wptr=&wallusrs[usrnum];
     setbtv(wallbb);
     while (i < USERPAGE) {
          got=agtbtv(&wall,spr(KEYFMT,spr("%ld",wptr->msgno)),0);
          if (wptr->msgno == newest) {
               i=USERPAGE+4;     /* (sic) any value past the end       */
          }
          else {
               wptr->msgno=wall.msgno;
               if (got) {
                    prf("\33[1;3%dm",i%NCOLORS+1);
                    prfmsg(WALLLI,wall.text);
                    outprf(usrnum);
               }
               i++;
          }
     }
     clrprf();
     rstbtv();
     rdr.count=i-1;
     strcpy(rdr.userid,usaptr->userid);
     setbtv(rdrbb);
     if (acqbtv(NULL,usaptr->userid,0)) {
          updbtv(&rdr);
     }
     rstbtv();
}

/*
 * Has the current user written the last two messages?
 * Holders of the sysop key are never held back.
 */
int
wrotlast(void)
{
     if (!hasmkey(CLNKEY) && sameas(usaptr->userid,lastuid)
      && sameas(usaptr->userid,prevuid)) {
          return(1);
     }
     return(0);
}

/*
 * Add a message by the current user to the wall.
 * Take the next number and remember the last two writers.
 */
int
addmsg(char *text)
{
     newest++;
     setbtv(wallbb);
     strcpy(prevuid,lastuid);
     strcpy(lastuid,usaptr->userid);
     if (!qeqbtv(spr(KEYFMT,spr("%ld",newest)),0)) {
          setmem(&wall,sizeof(struct wallrec),0);
          strcpy(wall.text,text);
          strcpy(wall.userid,usaptr->userid);
          wall.msgno=newest;
          strcpy(wall.key,spr(KEYFMT,spr("%ld",newest)));
          insbtv(&wall);
     }
     rstbtv();
     return(0);
}

/*
 * Handle the global commands ;wall (read) and ;graf (write).
 * Return -1 if the line was one of them, 0 if not.
 */
int
walglo(void)
{
     long start;

     wptr=&wallusrs[usrnum];
     setmbk(wallmb);
     if (margc >= 1 && sameas(margv[0],";wall")) {
          prfmsg(GRHEAD);
          outprf(usrnum);
          if (margc == 2) {
               if (sameas(margv[1],"f")) {
                    wptr->msgno=0L;
                    usrpage();
                    if (wptr->msgno < newest) {
                         prfmsg(MORGRF);
                    }
               }
               else if (hasmkey(CLNKEY) && (start=atoi(margv[1])) > 1L
                && start <= newest) {
                    wptr->msgno=start;
                    syspage();
                    if (wptr->msgno < newest) {
                         prfmsg(MORGRS);
                    }
               }
               else if (hasmkey(CLNKEY) && sameas(margv[1],"sf")) {
                    wptr->msgno=0L;
                    syspage();
                    if (wptr->msgno < newest) {
                         prfmsg(MORGRS);
                    }
               }
               else if (hasmkey(CLNKEY) && sameas(margv[1],"s")) {
                    syspage();
                    if (wptr->msgno < newest) {
                         prfmsg(MORGRS);
                    }
               }
               else {
                    usrpage();
                    if (wptr->msgno < newest) {
                         prfmsg(MORGRF);
                    }
               }
          }
          else {
               usrpage();
               if (wptr->msgno < newest) {
                    prfmsg(MORGRF);
               }
          }
          outprf(usrnum);
          return(-1);
     }
     if (margc >= 1 && sameas(margv[0],";graf")) {
          if (margc == 1) {
               prfmsg(WRHELP);
          }
          else {
               rstrin();
               if (strlen(margv[1]) < MINLEN) {
                    prfmsg(GRSHRT);
               }
               else if (strlen(margv[1]) > MAXLEN) {
                    prfmsg(GRLONG);
               }
               else if (wrotlast()) {
                    prfmsg(WAITNX);
               }
               else if (!chkpfn()) {
                    addmsg(margv[1]);
                    prfmsg(GRDONE);
               }
               else {
                    prfmsg(PRFWRD);
               }
          }
          outprf(usrnum);
          return(-1);
     }
     return(0);
}

/*
 * Nightly cleanup: drop the oldest messages and count down the demo.
 * Keep about KEEPMSG messages; recreate the demo record if it is gone.
 */
void
walmcu(void)
{
     setbtv(wallbb);
     if (agebtv(&wall,spr(KEYFMT,spr("%ld",1)),0)) {
          while (wall.msgno+KEEPMSG < newest) {
               delbtv();
               if (!agebtv(&wall,spr(KEYFMT,spr("%ld",1)),0)) {
                    wall.msgno=newest;
               }
          }
     }
     rstbtv();
     setbtv(rdrbb);
     if (!acqbtv(&rdr,DEMOUID,0)) {
          setmem(&rdr,sizeof(struct reader),0);
          strcpy(rdr.userid,DEMOUID);
          rdr.count=SHORTDEM;
          insbtv(&rdr);
     }
     else {
          rdr.count=rdr.count-1L;
          updbtv(&rdr);
     }
     rstbtv();
}

/*
 * Load, or create, the reader record of a user who logs on.
 * Return 0, as the server expects of a logon routine with nothing to say.
 */
int
wallon(void)
{
     setbtv(rdrbb);
     wptr=&wallusrs[usrnum];
     if (!acqbtv(&rdr,usaptr->userid,0)) {
          setmem(&rdr,sizeof(struct reader),0);
          strcpy(rdr.userid,usaptr->userid);
          rdr.count=0L;
          insbtv(&rdr);
     }
     wptr->count=rdr.count;
     rstbtv();
     return(0);
}

/*
 * Write back the reader record of a user who hangs up.
 */
void
walhup(void)
{
     wptr=&wallusrs[usrnum];
     setmem(&rdr,sizeof(struct reader),0);
     setbtv(rdrbb);
     strcpy(rdr.userid,usaptr->userid);
     rdr.count=wptr->count;
     setbtv(rdrbb);                /* (sic) set twice, restored once       */
     if (acqbtv(NULL,usaptr->userid,0)) {
          updbtv(&rdr);
     }
     rstbtv();
}

/*
 * Close the files at system shutdown.
 */
void
walfin(void)
{
     clsmsg(wallmb);
     clsbtv(wallbb);               /* (sic) rdrbb is left open             */
}

/*
 * Retain the shipped internal support routine.
 * Keep its inputs, state updates and evaluation order unchanged.
 */
void
gencode(void)
{
     char code[CODSIZ];

     code[0]=(bturno[regtab[0]]*bturno[regtab[1]]*regtab[2]
             +bturno[regtab[3]])%26+'A';
     code[1]=(bturno[regtab[4]]*regtab[5]
             +bturno[regtab[6]]*regtab[7]
             +bturno[regtab[8]]*regtab[9])%26+'A';
     code[2]=(bturno[regtab[10]]*regtab[11]
             +bturno[regtab[12]]*bturno[regtab[13]]+regtab[14])%26+'A';
     code[3]=(bturno[regtab[15]]+bturno[regtab[16]]+bturno[regtab[17]]
             +bturno[regtab[18]]*regtab[19])%26+'A';
     code[4]=(bturno[regtab[20]]+bturno[regtab[21]]*regtab[22]
             +bturno[regtab[23]])%26+'A';
     code[5]=(bturno[regtab[24]]*regtab[25]
             +bturno[regtab[26]]+regtab[27])%26+'A';
     code[6]=(bturno[regtab[28]]*bturno[regtab[29]])%26+'A';
     code[7]=(bturno[regtab[30]]
             +bturno[regtab[31]]*bturno[regtab[32]])%26+'A';
     code[8]='\0';
     strcpy(regcode,code);
}

/*
 * Check the current input line for profanity.
 * Return 1 if the message must be refused; send any output already prepared.
 */
int
chkpfn(void)
{
     int refuse=0;

     if (profok) {
          return(0);
     }
#ifdef GCWINNT
     if (usroff(usrnum)->pfnacc > KICKPFN) {
#else
     if (user[usrnum].pfnacc > KICKPFN) {
#endif
          btuinj(usrnum,RING);
          prf("");
          refuse=1;
     }
#ifdef GCWINNT
     else if (pfnlvl >= 2 && usroff(usrnum)->pfnacc > SCOLDPFN) {
#else
     else if (pfnlvl >= 2 && user[usrnum].pfnacc > SCOLDPFN) {
#endif
          prfmsg(RAUNCH);
          refuse=1;
     }
     else if (pfnlvl > 0) {
          refuse=1;
     }
     outprf(usrnum);
     return(refuse);
}
