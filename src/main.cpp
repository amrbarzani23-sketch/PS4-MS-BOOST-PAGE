#include <stdint.h>
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/UserService.h>
#include <orbis/Pad.h>

namespace {
constexpr uint32_t kPadButtonLeft = 0x0080u;
constexpr uint32_t kPadButtonRight = 0x0020u;
constexpr int kWidth = 1920;
constexpr int kHeight = 1080;
} // namespace

int main(void) {
    if (sceUserServiceInitialize(nullptr) < 0) {
        return -1;
    }

    OrbisUserServiceUserId userId = ORBIS_USER_SERVICE_USER_ID_INVALID;
    if (sceUserServiceGetInitialUser(&userId) < 0 || userId == ORBIS_USER_SERVICE_USER_ID_INVALID) {
        sceUserServiceTerminate();
        return -1;
    }

    if (scePadInit() < 0) {
        sceUserServiceTerminate();
        return -1;
    }

    int32_t padHandle = scePadOpen(userId, 0, 0, nullptr);
    if (padHandle < 0) {
        scePadTerminate();
        sceUserServiceTerminate();
        return -1;
    }

    int32_t videoHandle = sceVideoOutOpen(0, ORBIS_VIDEO_OUT_BUS_MAIN, 0, nullptr);
    if (videoHandle < 0) {
        scePadClose(padHandle);
        scePadTerminate();
        sceUserServiceTerminate();
        return -1;
    }

    // Keep your existing VideoOut buffer setup and flipQueue here.
    int currentBuffer = 0;
    void* buffers[2] = {nullptr, nullptr};
    int barX = 0;

    while (true) {
        OrbisPadData padData{};
        if (scePadReadState(padHandle, &padData) == 0 && padData.connected) {
            int move = 0;

            if (padData.buttons & kPadButtonLeft) {
                move -= 12;
            }
            if (padData.buttons & kPadButtonRight) {
                move += 12;
            }

            // Left stick X is 0..255 with ~128 as center; add a small deadzone.
            const int stickX = static_cast<int>(padData.leftStick.x) - 128;
            if (stickX < -24 || stickX > 24) {
                move += stickX / 8;
            }

            barX = (barX + move) % kWidth;
            if (barX < 0) {
                barX += kWidth;
            }
        }

        // Draw your framebuffer using buffers[currentBuffer] and barX, then submit flip.
        (void)buffers;
        currentBuffer = (currentBuffer + 1) % 2;
    }
}
