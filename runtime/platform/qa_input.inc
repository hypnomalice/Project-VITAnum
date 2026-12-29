/* Opt-in native SDK input/capture test harness. Only the separate private QA
 * profile enables qa.enabled. This operates below the original game's input
 * snapshot; it never edits game state or saves to manufacture a test result. */
static int sQAEnabled=-1;
static unsigned sQAFrames,sQAMask,sQAPolls,sQASequence;
static int sQAX=-1,sQAY=-1,sQATouchActive,sQAOwnsInput;
static int sQADisplayTouch;

int Vitanum_QAEnabled(void)
{
    if (sQAEnabled<0) {
        FILE *file=fopen("qa.enabled","rb");
        sQAEnabled=file!=NULL;
        if (file) { fclose(file);Vitanum_Log("independent native QA input enabled"); }
    }
    return sQAEnabled;
}

int Vitanum_QAStartChoice(void)
{
    if (Vitanum_AutoTestEnabled()) return 1;
    if (!Vitanum_QAEnabled()) return -1;
    FILE *file=fopen("qa-start.txt","r");
    int choice=-1;
    if (file) { if(fscanf(file,"%d",&choice)!=1)choice=-1;fclose(file); }
    return choice>=0 && choice<4 ? choice : -1;
}

#ifdef __cplusplus
extern "C" int Vitanum_CaptureDemoEnabled(void);
extern "C" unsigned Vitanum_CaptureDemoButtons(unsigned physical);
#else
extern int Vitanum_CaptureDemoEnabled(void);
extern unsigned Vitanum_CaptureDemoButtons(unsigned physical);
#endif

static unsigned QAButtons(unsigned physical)
{
    sQATouchActive=sQAOwnsInput=0;
    if (Vitanum_CaptureDemoEnabled()) {
        sQAOwnsInput = 1;
        return Vitanum_CaptureDemoButtons(physical);
    }
    if (Vitanum_AutoTestEnabled()) {
        unsigned mask = Vitanum_AutoTestInput(&sQAX, &sQAY);
        sQAOwnsInput = sQADisplayTouch = 1;
        sQATouchActive = sQAX >= 0;
        return mask;
    }
    if (!Vitanum_QAEnabled()) return physical;
    if (!(sQAPolls++%6)) {
        FILE *file=fopen("qa-input.request","r");
        if (file) {
            unsigned sequence=0,frames=0,mask=0;
            int x=-1,y=-1,display=0;
            int fields=fscanf(file,"%u %u %x %d %d %d",&sequence,&frames,&mask,&x,&y,&display);
            fclose(file);
            if ((fields==3 || fields==5 || fields==6) && (display==0 || display==1) && frames>0 && frames<=3600 && mask<=0x0fff
                && ((x==-1 && y==-1) || (x>=0 && x<(display ? 960 : 256) && y>=0 && y<(display ? 544 : 192)))) {
                sQAFrames=frames;sQAMask=mask;sQAX=x;sQAY=y;sQASequence=sequence;
                sQADisplayTouch=display;
                FILE *ack=fopen("qa-input.accepted","w");
                if (ack) { fprintf(ack,"%u %u %x %d %d\n",sequence,frames,mask,x,y);fclose(ack); }
                fprintf(stderr,"[qa input] %u: %u refreshes, mask 0x%x, touch %d/%d\n",sequence,frames,mask,x,y);
            } else Vitanum_Log("invalid private QA input request rejected");
            remove("qa-input.request");
        }
    }
    if (!sQAFrames) return physical;
    --sQAFrames;sQAOwnsInput=1;sQATouchActive=sQAX>=0;
    if (!sQAFrames) {
        FILE *done=fopen("qa-input.completed","w");
        if (done) { fprintf(done,"%u\n",sQASequence);fclose(done); }
    }
    return sQAMask;
}

static void QATouch(void)
{
    if (!sQAOwnsInput) return;
    if (sQADisplayTouch) return; // Already passed through actual display routing.
    s_tpData.touch=sQATouchActive;
    if (sQATouchActive) { s_tpData.x=sQAX;s_tpData.y=sQAY; }
}
