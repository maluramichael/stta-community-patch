/* Erzeugt von tools/make_patch.py, nicht von Hand ändern. */
#ifndef PATCH_TABLE_H
#define PATCH_TABLE_H

struct patch_step { const wchar_t *dst; const wchar_t *src; const char *src_sha; const wchar_t *delta; const char *dst_sha; };
struct patch_version { const wchar_t *name; const char *exe_sha; const char *d3d_sha; const struct patch_step *steps; int n_steps; };

static const struct patch_step steps_10[] = {
    { L"StarshipTroopers.exe", L"StarshipTroopers.exe", "b4edfd881b480689a8eb35f584d8f925fed08f3336acc78a2be9f8faae5523b2", L"10-StarshipTroopers.exe.dlt", "e0a4c8ad40ab6b36024c711c39f16ddb7f3534f70324f4f25ecf74b35dc9c74e" },
    { L"D3D.dll", L"D3D.dll", "1a48209613ce9ab5c0ab1f6412433031b32b00dcc75027f3d56a67817117d44d", L"10-D3D.dll.dlt", "47da49497be2f0c0688411e01936e530beefc0e3284002c22ed639b109168faa" },
    { L"FONTS\\Fonts_eng.b2d", L"fonts\\font.b2d", "f4bc8f010a9eb4d2daa701281e852c103dcbbb2e6adf367866580dd47b4a61f9", L"10-Fonts_eng.b2d.dlt", "198a2647989cd808fd3006ca14a54a20d2030680c67c0f6804eb26c03a257845" },
    { L"FONTS\\Fonts_ger.b2d", L"fonts\\font.b2d", "f4bc8f010a9eb4d2daa701281e852c103dcbbb2e6adf367866580dd47b4a61f9", L"10-Fonts_ger.b2d.dlt", "5837736f0c84c9bd33310adc81fae4d1c8cee78e181f81952655b19e175bea47" },
    { L"FONTS\\Textures\\font.ppm", L"FONTS\\Textures\\font.ppm", "15441ca7f781453334301d61df4a438bbfabf8b63eccf12ca782b60fabcf5572", L"10-font.ppm.dlt", "f8bc9edc0c8b8d7515b82a3e235bab4c4b7e4f0b1a35ea9f5bbb525a2b2810d7" },
    { L"FONTS\\Textures\\verdana.ppm", L"FONTS\\Textures\\verdana.ppm", "bdb7487e059d2f7f74e6568ade16a5302be03451665c3b676943d458fca2c685", L"10-verdana.ppm.dlt", "4d39c04d6780662eb5a9116b7483c60d32848122cb48cf65bebfbf7a517f78a4" },
};

static const struct patch_step steps_11[] = {
    { L"StarshipTroopers.exe", L"StarshipTroopers.exe", "9681f2041499859391fdac0d40a11c4ff7ed85f4d5b584b487e833cb0976889e", L"11-StarshipTroopers.exe.dlt", "e0a4c8ad40ab6b36024c711c39f16ddb7f3534f70324f4f25ecf74b35dc9c74e" },
    { L"D3D.dll", L"D3D.dll", "f426e14e4fe1709f8ba2b0f20695bc0dc0d1852d4357f511cf2f6d1a20e1e5c3", L"11-D3D.dll.dlt", "47da49497be2f0c0688411e01936e530beefc0e3284002c22ed639b109168faa" },
};

static const struct patch_version patch_versions[] = {
    { L"1.0 (CD)", "b4edfd881b480689a8eb35f584d8f925fed08f3336acc78a2be9f8faae5523b2", "1a48209613ce9ab5c0ab1f6412433031b32b00dcc75027f3d56a67817117d44d", steps_10, 6 },
    { L"Patch 1.1", "9681f2041499859391fdac0d40a11c4ff7ed85f4d5b584b487e833cb0976889e", "f426e14e4fe1709f8ba2b0f20695bc0dc0d1852d4357f511cf2f6d1a20e1e5c3", steps_11, 2 },
    { L"Nvidia patch", "e0a4c8ad40ab6b36024c711c39f16ddb7f3534f70324f4f25ecf74b35dc9c74e", "47da49497be2f0c0688411e01936e530beefc0e3284002c22ed639b109168faa", 0, 0 },
};

#endif
