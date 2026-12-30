#include "types.h"
#include "framebuffer.h"
#include "input_ps4.h"
#include "game_world.h"
#include "renderer3d.h"

#ifdef __ORBIS__
#include <orbis/libkernel.h>
#include <orbis/Sysmodule.h>
#endif

static GameWorld g_world;
static PS4Framebuffer g_fb;
static PS4InputManager g_input;
static Renderer3D g_renderer;

int main(void) {
#ifdef __ORBIS__
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_USER_SERVICE);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_PAD);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_VIDEO_OUT);
#endif

    if (!g_fb.Init()) {
        return -1;
    }

    g_input.Init();
    g_world.InitMenu();

    const float fixedDt = 1.0f / 60.0f;

    while (true) {
        g_input.Poll();
        g_world.Update(g_input, fixedDt);

        g_fb.BeginFrame();
        g_renderer.RenderFrame(g_fb, g_world, g_input.GetConnectedCount());
        g_fb.EndFrame();
    }

    g_fb.Shutdown();
    return 0;
}
