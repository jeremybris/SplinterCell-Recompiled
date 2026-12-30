// Shader model 3.0: which draws of a frame are the lit world. The renderer's side is src/common/render_light.cpp.
#include <cstring>

#include "common/extras.h"
#include "common/render_extras.h"
#include "game/view.h"
#include "xdk/d3d8.h"
#include "xdk/hle.h"

// 0xBFB70 (view, render interface) draws a view: the world, the views inside it such as the sky's, then its glow
X86_EXTERN_FUNC(__imp__sub_000BFB70);
X86_FUNC(sub_000BFB70) {
    const bool lit = extras::shader_model >= 3 && view::Plain(base, view::Read(base, ctx.esp + 4));
    if (lit) d3d::Post(extras::kLightBegins);
    __imp__sub_000BFB70(ctx, base);
    if (lit) d3d::Post(extras::kLightEnds);
}

// 0x1061F0, a method of the render interface: glow, or what night and thermal vision make of the picture
X86_EXTERN_FUNC(__imp__sub_001061F0);
X86_FUNC(sub_001061F0) {
    if (extras::shader_model >= 3) d3d::Post(extras::kLightEnds);
    __imp__sub_001061F0(ctx, base);
}
