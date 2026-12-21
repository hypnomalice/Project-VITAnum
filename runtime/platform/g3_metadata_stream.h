/* Parallel vertices retain the original 40-byte SDK ABI. RGB carries ID and
 * side-edge bounds only in an auxiliary draw; XYZW, UV and alpha stay intact. */
#ifndef VITANUM_G3_METADATA_STREAM_H
#define VITANUM_G3_METADATA_STREAM_H
#include <vector>
#include <cstddef>
class VitanumG3MetadataStream {
    G3SIM_Vertex_t pending{};
    std::vector<G3SIM_Vertex_t> current,deferred;
public:
    void set(const G3SIM_Vertex_t &value) { pending=value; }
    void append(unsigned index) {
        if(current.size()<=index)current.resize(index+1);
        current[index]=pending;
    }
    bool defer(unsigned count,std::size_t expectedOffset) {
        if(count>current.size() || deferred.size()!=expectedOffset)return false;
        deferred.insert(deferred.end(),current.begin(),current.begin()+count);
        return true;
    }
    const G3SIM_Vertex_t *data() const { return current.data(); }
    const G3SIM_Vertex_t *deferredData(std::size_t offset) const { return deferred.data()+offset; }
    void clearDeferred() { deferred.clear(); }
};
static inline G3SIM_Vertex_t Vitanum_MetadataVertex(G3SIM_Vertex_t vertex,
    unsigned polygonAttr,bool rowEdge,int leftEnd,int rightFirst) {
    unsigned code=((polygonAttr>>24)&63) | (rowEdge?64:0) | ((polygonAttr&0x8000)?128:0);
    vertex.r=code/255.0f;vertex.g=leftEnd/512.0f;vertex.b=rightFirst/512.0f;
    return vertex;
}
#endif
