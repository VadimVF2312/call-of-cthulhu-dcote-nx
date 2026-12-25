#pragma once
// ID3DBlob and the primitive topologies, as the shared GPU code names them
#include <windows.h>

#include <atomic>
#include <cstddef>
#include <vector>

struct IUnknown {
    virtual ~IUnknown() = default;
    uint32_t AddRef() { return ++refs_; }
    uint32_t Release() {
        uint32_t n = --refs_;
        if (!n) delete this;
        return n;
    }

private:
    std::atomic<uint32_t> refs_{1};
};

struct ID3DBlob : IUnknown {
    explicit ID3DBlob(size_t n) : bytes(n) {}
    void* GetBufferPointer() { return bytes.data(); }
    size_t GetBufferSize() const { return bytes.size(); }
    std::vector<uint8_t> bytes;
};

enum D3D_PRIMITIVE_TOPOLOGY {
    D3D_PRIMITIVE_TOPOLOGY_UNDEFINED = 0,
    D3D_PRIMITIVE_TOPOLOGY_POINTLIST = 1,
    D3D_PRIMITIVE_TOPOLOGY_LINELIST = 2,
    D3D_PRIMITIVE_TOPOLOGY_LINESTRIP = 3,
    D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST = 4,
    D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP = 5,
};
