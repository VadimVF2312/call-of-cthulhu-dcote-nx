#pragma once
// The Direct3D 12 names in gpu/ext.h, a game's hooks into that renderer: declared for the shared code to compile,
// never used by the port, which has no such renderer
#include <d3dcommon.h>
#include <dxgiformat.h>

struct ID3D12Resource : IUnknown {};
struct ID3D12Device : IUnknown {};
struct ID3D12GraphicsCommandList : IUnknown {};
enum D3D12_RESOURCE_STATES { D3D12_RESOURCE_STATE_COMMON = 0, D3D12_RESOURCE_STATE_COPY_DEST = 0x400 };
struct D3D12_CPU_DESCRIPTOR_HANDLE {
    size_t ptr;
};
