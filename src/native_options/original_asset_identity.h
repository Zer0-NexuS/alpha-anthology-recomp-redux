#pragma once
#include <array>
#include <cstdint>
namespace alpha::native_options {
struct AssetIdentity { const char* name; unsigned bytes; const char* sha256; };
inline constexpr std::array originalMenuAssets{
    AssetIdentity{"icons.rgba", 24592, "162ed889730411376f3bf9965b2982e4d9e0d6324e05125fe55bda8c4539d297"},
    AssetIdentity{"background.rgba", 344080, "bcb2f6f8da016db0211ea6078cfbd5cbbeb22d9b9b1c3c98dc84ab650734dfdc"},
    AssetIdentity{"font.rgba", 12492816, "a520f4ee3139a71bd80d05a7542347ec89bdcbd747f921585e8e72a66e105af5"},
    AssetIdentity{"system.elf", 572352, "45023320e27d6b1bfa2c1f4ebbb66aa93e5b9117650fe78d87667dbcfbf469be"},
    AssetIdentity{"resident.module", 81536, "3e050e285e0be320cd0c28a9ba997a7e9f643ab155744641ab21ae6297c6e016"},
    AssetIdentity{"gold.module", 5843840, "38946309c1a01b3ea0c63465c12e21fdec6a178dcd67e3a12e789f26b59c20c5"},
    AssetIdentity{"menu-sfx.pcm", 69616, "8476f234e03a2ead7eee4836c141722cc0c758f38794d30e1b95e28d5bea6611"},
};
}
