#pragma once
#include <d3dcommon.h>

inline HRESULT D3DCreateBlob(size_t size, ID3DBlob** out) {
    *out = new ID3DBlob(size);
    return S_OK;
}
