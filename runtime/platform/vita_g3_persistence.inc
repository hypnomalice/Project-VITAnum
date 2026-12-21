/* Opt-in contract probe across adjacent 60 Hz VBlanks of the real game. */
static void CaptureG3Persistence()
{
    static const bool enabled=[]() {
        FILE *f=fopen("g3-persistence.enabled","rb");
        if(f)fclose(f);
        return f!=nullptr;
    }();
    int tick=Vitanum_DevReplayTick();
    if(!enabled || tick<348 || tick>362) return;
    std::vector<unsigned char> pixels(256*384*4);
    glFinish();
    glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    SDL_Delay(2);
    glReadPixels(0,0,256,384,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
    unsigned covered=0;
    for(size_t i=3;i<pixels.size();i+=4) covered+=pixels[i]>0;
    FILE *report=fopen("g3-persistence.csv",tick==348?"w":"a");
    if(report) {
        if(tick==348)fputs("frame,tick,swap,covered_pixels\n",report);
        fprintf(report,"%u,%d,%u,%u\n",sRenderFrame,tick,
            (unsigned)G3SIM_SwapBuffersCalledThisFrame(),covered);
        fclose(report);
    }
    char path[64]; snprintf(path,sizeof(path),"persistence-%04d.rgba",tick);
    FILE *file=fopen(path,"wb");
    if(file){fwrite(pixels.data(),1,pixels.size(),file);fclose(file);}
}
