#ifndef VITANUM_G3_TRACE_API_H
#define VITANUM_G3_TRACE_API_H
#include <simulator/g3_handler.h>
#include <simulator/g3_draw.h>
extern "C" void Vitanum_G3TracePolygon(const G3SIM_FxVtx_t *,unsigned,
    const G3SIM_Vertex_t *,unsigned,unsigned,unsigned,unsigned,unsigned);
extern "C" bool Vitanum_DSScanlinesEnabled(void);
extern "C" bool Vitanum_G3MetadataEnabled(void);
extern "C" void Vitanum_G3SetVertexMetadata(const G3SIM_Vertex_t *);
extern "C" void Vitanum_G3MetadataClear(void);
extern "C" void Vitanum_RunG3EdgeProbe(void);
extern "C" void Vitanum_RunG3LayerProbe(void);
extern "C" void Vitanum_RunG3SamplingProbe(void);
extern "C" void Vitanum_RunG3ResolveProbe(void);
extern "C" void Vitanum_InitializeG3PolygonIDs(unsigned framebuffer, unsigned width, unsigned height);
extern "C" int Vitanum_WidescreenEnabled(void);
extern "C" unsigned Vitanum_G3PolygonIDClearMask(void);
extern "C" void Vitanum_RunG3IDProbe(unsigned framebuffer);
#endif
