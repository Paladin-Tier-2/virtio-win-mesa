/*
 * SPDX-License-Identifier: MIT
 *
 * Compares ID2D1DeviceContext2::DrawInk and realized path geometry output
 * between D3D_DRIVER_TYPE_HARDWARE (Yttrium) and D3D_DRIVER_TYPE_WARP.
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <d2d1_2.h>
#include <d2d1_3.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

static bool
render_ink(D3D_DRIVER_TYPE drv, int width, int height, std::vector<uint8_t> &out_rgb)
{
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL fls[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
    ID3D11Device *dev = nullptr;
    ID3D11DeviceContext *ctx = nullptr;
    if (FAILED(D3D11CreateDevice(nullptr, drv, nullptr, flags, fls, 2,
                                 D3D11_SDK_VERSION, &dev, &fl, &ctx)))
        return false;

    IDXGIDevice *dxgiDev = nullptr;
    dev->QueryInterface(__uuidof(IDXGIDevice), (void **)&dxgiDev);

    D3D11_TEXTURE2D_DESC td = {};
    td.Width = width;
    td.Height = height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    ID3D11Texture2D *tex = nullptr;
    dev->CreateTexture2D(&td, nullptr, &tex);

    IDXGISurface *surf = nullptr;
    tex->QueryInterface(__uuidof(IDXGISurface), (void **)&surf);

    ID2D1Factory3 *fac = nullptr;
    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory3),
                      nullptr, (void **)&fac);
    ID2D1Device2 *d2dDev = nullptr;
    fac->CreateDevice(dxgiDev, &d2dDev);
    ID2D1DeviceContext2 *dc = nullptr;
    d2dDev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &dc);

    D2D1_BITMAP_PROPERTIES1 bp = {};
    bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
    bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
    bp.dpiX = 96.0f;
    bp.dpiY = 96.0f;
    bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW;
    ID2D1Bitmap1 *bmp = nullptr;
    dc->CreateBitmapFromDxgiSurface(surf, &bp, &bmp);
    dc->SetTarget(bmp);

    ID2D1SolidColorBrush *black = nullptr, *red = nullptr, *blue = nullptr;
    D2D1_COLOR_F cBlack = { 0.0f, 0.0f, 0.0f, 1.0f };
    D2D1_COLOR_F cRed = { 0.8f, 0.1f, 0.1f, 1.0f };
    D2D1_COLOR_F cBlue = { 0.1f, 0.2f, 0.85f, 1.0f };
    dc->CreateSolidColorBrush(&cBlack, nullptr, &black);
    dc->CreateSolidColorBrush(&cRed, nullptr, &red);
    dc->CreateSolidColorBrush(&cBlue, nullptr, &blue);

    ID2D1InkStyle *inkStyle = nullptr;
    D2D1_INK_STYLE_PROPERTIES isp = {};
    isp.nibShape = D2D1_INK_NIB_SHAPE_ROUND;
    isp.nibTransform = D2D1::Matrix3x2F::Identity();
    dc->CreateInkStyle(&isp, &inkStyle);

    ID2D1Ink *inkBox = nullptr;
    D2D1_INK_POINT sp0 = { 30.0f, 30.0f, 1.5f };
    dc->CreateInk(&sp0, &inkBox);
    D2D1_INK_BEZIER_SEGMENT boxSegs[4] = {
        { { 180, 30, 1.5f },  { 330, 30, 1.5f },  { 480, 30, 1.5f } },
        { { 480, 70, 1.5f },  { 480, 110, 1.5f }, { 480, 150, 1.5f } },
        { { 330, 150, 1.5f }, { 180, 150, 1.5f }, { 30, 150, 1.5f } },
        { { 30, 110, 1.5f },  { 30, 70, 1.5f },   { 30, 30, 1.5f } },
    };
    inkBox->AddSegments(boxSegs, 4);

    ID2D1Ink *inkWave = nullptr;
    D2D1_INK_POINT wp0 = { 20.0f, 230.0f, 1.2f };
    dc->CreateInk(&wp0, &inkWave);
    D2D1_INK_BEZIER_SEGMENT wsegs[12];
    for (int i = 0; i < 12; ++i) {
        float x0 = 20.0f + i * 38.0f;
        float dy = (i & 1) ? -25.0f : 25.0f;
        wsegs[i] = {
            { x0 + 12.0f, 230.0f + dy, 1.0f + (i % 3) * 0.4f },
            { x0 + 26.0f, 230.0f + dy, 1.4f },
            { x0 + 38.0f, 230.0f, 1.2f },
        };
    }
    inkWave->AddSegments(wsegs, 12);

    dc->BeginDraw();
    D2D1_COLOR_F white = { 1.0f, 1.0f, 1.0f, 1.0f };
    dc->Clear(&white);
    dc->DrawInk(inkBox, black, inkStyle);
    dc->DrawInk(inkWave, red, inkStyle);
    HRESULT endHr = dc->EndDraw();

    td.Usage = D3D11_USAGE_STAGING;
    td.BindFlags = 0;
    td.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D *stage = nullptr;
    dev->CreateTexture2D(&td, nullptr, &stage);
    ctx->CopyResource(stage, tex);
    ctx->Flush();

    D3D11_MAPPED_SUBRESOURCE map = {};
    bool ok = SUCCEEDED(endHr) && SUCCEEDED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &map));
    if (ok) {
        out_rgb.resize((size_t)width * height * 3);
        for (int y = 0; y < height; ++y) {
            const uint8_t *row = (const uint8_t *)map.pData + y * map.RowPitch;
            uint8_t *dst = out_rgb.data() + (size_t)y * width * 3;
            for (int x = 0; x < width; ++x) {
                dst[x * 3 + 0] = row[x * 4 + 2];
                dst[x * 3 + 1] = row[x * 4 + 1];
                dst[x * 3 + 2] = row[x * 4 + 0];
            }
        }
        ctx->Unmap(stage, 0);
    }

    stage->Release();
    inkBox->Release();
    inkWave->Release();
    inkStyle->Release();
    black->Release();
    red->Release();
    blue->Release();
    bmp->Release();
    dc->Release();
    d2dDev->Release();
    fac->Release();
    surf->Release();
    tex->Release();
    dxgiDev->Release();
    ctx->Release();
    dev->Release();
    return ok;
}

int
main(void)
{
    const int W = 512, H = 512;
    std::vector<uint8_t> hw, warp;
    if (!render_ink(D3D_DRIVER_TYPE_HARDWARE, W, H, hw) ||
        !render_ink(D3D_DRIVER_TYPE_WARP, W, H, warp)) {
        printf("FAIL: Direct2D DrawInk setup failed\n");
        return 2;
    }

    int max_diff = 0;
    int px_gt_10 = 0;
    int px_gt_50 = 0;
    for (int i = 0; i < W * H; ++i) {
        int dr = std::abs((int)hw[i * 3 + 0] - (int)warp[i * 3 + 0]);
        int dg = std::abs((int)hw[i * 3 + 1] - (int)warp[i * 3 + 1]);
        int db = std::abs((int)hw[i * 3 + 2] - (int)warp[i * 3 + 2]);
        int d = dr > dg ? (dr > db ? dr : db) : (dg > db ? dg : db);
        if (d > max_diff)
            max_diff = d;
        if (d > 10)
            px_gt_10++;
        if (d > 50)
            px_gt_50++;
    }

    bool pass = (max_diff <= 4 && px_gt_10 == 0);
    printf("%s d2d_ink_repro max_diff=%d px_gt_10=%d px_gt_50=%d\n",
           pass ? "PASS" : "FAIL", max_diff, px_gt_10, px_gt_50);
    return pass ? 0 : 1;
}
