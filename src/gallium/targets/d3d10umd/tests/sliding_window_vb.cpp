/*
 * SPDX-License-Identifier: MIT
 *
 * Verifies D3D11 instanced sliding-window vertex bindings where attribute
 * offsets exceed the per-instance stride (binding_span > stride), covering
 * dynamic staging uploads, direct-bound default buffers, and D3D11 OOB-zero
 * tail padding on tightly-sized dynamic buffers.
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static const char *kShaderSrc = R"(
struct VSIn {
    float2 qpos : POSITION;
    float4 p0   : TEXCOORD0;
    float4 p1   : TEXCOORD1;
};
struct VSOut {
    float4 pos : SV_POSITION;
    float4 col : COLOR0;
};
VSOut VSMain(VSIn i) {
    VSOut o;
    float2 xy = lerp(i.p0.xy, i.p1.xy, i.qpos.x);
    float r = lerp(i.p0.z, i.p1.z, i.qpos.x);
    o.pos = float4(xy.x, xy.y + i.qpos.y * r, 0.0, 1.0);
    o.col = float4(i.p1.x * 0.5 + 0.5, i.p1.y * 0.5 + 0.5, i.p1.z, 1.0);
    return o;
}
float4 PSMain(VSOut i) : SV_TARGET {
    return i.col;
}
)";

struct SegPoint {
    float x, y, r;
    uint32_t flags;
};

static int
run_case(ID3D11Device *dev, ID3D11DeviceContext *ctx,
         ID3D11VertexShader *vs, ID3D11PixelShader *ps,
         ID3D11InputLayout *il, ID3D11Buffer *quadVb,
         ID3D11RenderTargetView *rtv, ID3D11Texture2D *rt,
         ID3D11Texture2D *stage,
         const char *name, D3D11_USAGE usage,
         const SegPoint *pts, UINT bufBytes, UINT instances,
         float expR, float expG, float expB, float sampleX, float sampleY)
{
    D3D11_BUFFER_DESC bd = {};
    bd.ByteWidth = bufBytes;
    bd.Usage = usage;
    bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    bd.CPUAccessFlags = (usage == D3D11_USAGE_DYNAMIC) ? D3D11_CPU_ACCESS_WRITE : 0;

    ID3D11Buffer *instVb = nullptr;
    D3D11_SUBRESOURCE_DATA init = { pts, 0, 0 };
    HRESULT hr = dev->CreateBuffer(&bd, (usage == D3D11_USAGE_DEFAULT) ? &init : nullptr, &instVb);
    if (FAILED(hr)) {
        printf("FAIL %s: CreateBuffer hr=0x%lx\n", name, hr);
        return 1;
    }

    if (usage == D3D11_USAGE_DYNAMIC) {
        D3D11_MAPPED_SUBRESOURCE m = {};
        hr = ctx->Map(instVb, 0, D3D11_MAP_WRITE_DISCARD, 0, &m);
        if (FAILED(hr)) {
            instVb->Release();
            return 1;
        }
        memcpy(m.pData, pts, bufBytes);
        ctx->Unmap(instVb, 0);
    }

    float clearCol[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    ctx->ClearRenderTargetView(rtv, clearCol);
    D3D11_VIEWPORT vp = { 0, 0, 256, 256, 0.0f, 1.0f };
    ctx->RSSetViewports(1, &vp);
    ctx->OMSetRenderTargets(1, &rtv, nullptr);
    ctx->IASetInputLayout(il);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    ctx->VSSetShader(vs, nullptr, 0);
    ctx->PSSetShader(ps, nullptr, 0);

    ID3D11Buffer *vbs[2] = { quadVb, instVb };
    UINT strides[2] = { 8, 16 };
    UINT offsets[2] = { 0, 0 };
    ctx->IASetVertexBuffers(0, 2, vbs, strides, offsets);

    ctx->DrawInstanced(4, instances, 0, 0);
    ctx->CopyResource(stage, rt);
    ctx->Flush();

    D3D11_MAPPED_SUBRESOURCE sm = {};
    hr = ctx->Map(stage, 0, D3D11_MAP_READ, 0, &sm);
    if (FAILED(hr)) {
        instVb->Release();
        return 1;
    }
    int px = (int)((sampleX * 0.5f + 0.5f) * 255.0f);
    int py = (int)((-sampleY * 0.5f + 0.5f) * 255.0f);
    const uint8_t *p = (const uint8_t *)sm.pData + py * sm.RowPitch + px * 4;
    float gotR = p[0] / 255.0f;
    float gotG = p[1] / 255.0f;
    float gotB = p[2] / 255.0f;
    ctx->Unmap(stage, 0);
    instVb->Release();

    int ok = (fabsf(gotR - expR) < 0.03f &&
              fabsf(gotG - expG) < 0.03f &&
              fabsf(gotB - expB) < 0.03f);
    printf("%s %-28s got=(%.2f,%.2f,%.2f) exp=(%.2f,%.2f,%.2f)\n",
           ok ? "PASS" : "FAIL", name, gotR, gotG, gotB, expR, expG, expB);
    return ok ? 0 : 1;
}

int
main(void)
{
    D3D_FEATURE_LEVEL fl;
    ID3D11Device *dev = nullptr;
    ID3D11DeviceContext *ctx = nullptr;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0,
                                   nullptr, 0, D3D11_SDK_VERSION, &dev, &fl, &ctx);
    if (FAILED(hr)) {
        printf("CreateDevice failed hr=0x%lx\n", hr);
        return 2;
    }

    ID3DBlob *vsb = nullptr, *psb = nullptr, *err = nullptr;
    if (FAILED(D3DCompile(kShaderSrc, strlen(kShaderSrc), nullptr, nullptr, nullptr,
                          "VSMain", "vs_4_0", 0, 0, &vsb, &err)) ||
        FAILED(D3DCompile(kShaderSrc, strlen(kShaderSrc), nullptr, nullptr, nullptr,
                          "PSMain", "ps_4_0", 0, 0, &psb, &err))) {
        printf("Shader compile failed\n");
        return 2;
    }

    ID3D11VertexShader *vs = nullptr;
    ID3D11PixelShader *ps = nullptr;
    dev->CreateVertexShader(vsb->GetBufferPointer(), vsb->GetBufferSize(), nullptr, &vs);
    dev->CreatePixelShader(psb->GetBufferPointer(), psb->GetBufferSize(), nullptr, &ps);

    D3D11_INPUT_ELEMENT_DESC elems[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0,  0, D3D11_INPUT_PER_VERTEX_DATA,   0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1,  0, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
        { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1 },
    };
    ID3D11InputLayout *il = nullptr;
    hr = dev->CreateInputLayout(elems, 3, vsb->GetBufferPointer(), vsb->GetBufferSize(), &il);
    if (FAILED(hr)) {
        printf("CreateInputLayout failed hr=0x%lx\n", hr);
        return 2;
    }

    float quad[8] = { 0.0f, -1.0f, 0.0f, 1.0f, 1.0f, -1.0f, 1.0f, 1.0f };
    D3D11_BUFFER_DESC qd = { sizeof(quad), D3D11_USAGE_IMMUTABLE, D3D11_BIND_VERTEX_BUFFER, 0, 0, 0 };
    D3D11_SUBRESOURCE_DATA qi = { quad, 0, 0 };
    ID3D11Buffer *quadVb = nullptr;
    dev->CreateBuffer(&qd, &qi, &quadVb);

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = 256;
    td.Height = 256;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET;
    ID3D11Texture2D *rt = nullptr;
    dev->CreateTexture2D(&td, nullptr, &rt);
    ID3D11RenderTargetView *rtv = nullptr;
    dev->CreateRenderTargetView(rt, nullptr, &rtv);

    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D *stage = nullptr;
    dev->CreateTexture2D(&td, nullptr, &stage);

    /* Poison the dynamic staging arena with non-zero floats before tight OOB check. */
    SegPoint poison[64];
    for (int i = 0; i < 64; i++)
        poison[i] = { (i & 1) ? 0.9f : -0.9f, 0.0f, 0.9f, 0x3f700000u };
    int fails = 0;
    fails += run_case(dev, ctx, vs, ps, il, quadVb, rtv, rt, stage,
                      "warmup_poison", D3D11_USAGE_DYNAMIC, poison, sizeof(poison), 63,
                      0.95f, 0.50f, 0.90f, 0.0f, 0.0f);

    SegPoint pts1[4] = {
        { -0.9f, -0.8f, 0.05f, 0 },
        { -0.6f, -0.8f, 0.05f, 0 },
        { -0.2f,  0.4f, 0.30f, 0 },
        {  0.8f,  0.4f, 0.30f, 0 },
    };
    fails += run_case(dev, ctx, vs, ps, il, quadVb, rtv, rt, stage,
                      "dynamic_sliding_window", D3D11_USAGE_DYNAMIC, pts1, sizeof(pts1), 3,
                      0.90f, 0.70f, 0.30f, 0.3f, 0.4f);
    fails += run_case(dev, ctx, vs, ps, il, quadVb, rtv, rt, stage,
                      "default_sliding_window", D3D11_USAGE_DEFAULT, pts1, sizeof(pts1), 3,
                      0.90f, 0.70f, 0.30f, 0.3f, 0.4f);

    SegPoint ptsTight[2] = {
        { -0.95f, -0.9f, 0.05f, 0 },
        { -0.80f,  0.0f, 0.40f, 0 },
    };
    fails += run_case(dev, ctx, vs, ps, il, quadVb, rtv, rt, stage,
                      "dynamic_tight_oob_zero", D3D11_USAGE_DYNAMIC, ptsTight, sizeof(ptsTight), 2,
                      0.50f, 0.50f, 0.00f, -0.4f, 0.0f);

    printf("TOTAL_FAILS=%d\n", fails);
    return fails ? 1 : 0;
}
