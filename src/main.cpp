#include <stdint.h>
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/UserService.h>
#include <orbis/Pad.h>

namespace {
constexpr int kWidth = 1920;
constexpr int kHeight = 1080;
constexpr int kNumBuffers = 2;
constexpr size_t kFrameBytes = static_cast<size_t>(kWidth) * kHeight * 4;
constexpr size_t kMemAlign = 0x200000;
constexpr uint32_t kPadButtonLeft = 0x0080u;
constexpr uint32_t kPadButtonRight = 0x0020u;

size_t align_up(size_t v, size_t a) {
    return (v + (a - 1)) & ~(a - 1);
}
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

    int32_t videoHandle = sceVideoOutOpen(userId, ORBIS_VIDEO_OUT_BUS_MAIN, 0, nullptr);
    if (videoHandle < 0) {
        scePadClose(padHandle);
        scePadTerminate();
        sceUserServiceTerminate();
        return -1;
    }

    const size_t totalMem = align_up(kFrameBytes * kNumBuffers, kMemAlign);
    off_t physAddr = 0;
    if (sceKernelAllocateDirectMemory(0, SCE_KERNEL_MAIN_DMEM_SIZE, totalMem, kMemAlign, 3, &physAddr) < 0) {
        sceVideoOutClose(videoHandle);
        scePadClose(padHandle);
        scePadTerminate();
        sceUserServiceTerminate();
        return -1;
    }

    void* virtBase = nullptr;
    if (sceKernelMapDirectMemory(&virtBase, totalMem, 0x33, 0, physAddr, kMemAlign) < 0) {
        sceKernelReleaseDirectMemory(physAddr, totalMem);
        sceVideoOutClose(videoHandle);
        scePadClose(padHandle);
        scePadTerminate();
        sceUserServiceTerminate();
        return -1;
    }

    OrbisVideoOutBufferAttribute attr;
    sceVideoOutSetBufferAttribute(
        &attr,
        ORBIS_VIDEO_OUT_PIXEL_FORMAT_B8_G8_R8_A8_SRGB,
        ORBIS_VIDEO_OUT_TILING_MODE_LINEAR,
        0,
        kWidth,
        kHeight,
        kWidth
    );

    void* buffers[kNumBuffers] = {
        virtBase,
        static_cast<uint8_t*>(virtBase) + kFrameBytes
    };

    if (sceVideoOutRegisterBuffers(videoHandle, 0, buffers, kNumBuffers, &attr) < 0) {
        sceKernelReleaseDirectMemory(physAddr, totalMem);
        sceVideoOutClose(videoHandle);
        scePadClose(padHandle);
        scePadTerminate();
        sceUserServiceTerminate();
        return -1;
    }

    OrbisKernelEqueue flipQueue;
    sceKernelCreateEqueue(&flipQueue, "rave34_flip");
    sceVideoOutAddFlipEvent(flipQueue, videoHandle, nullptr);

    int currentBuffer = 0;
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
            const int stickX = static_cast<int>(padData.leftStick.x) - 128;
            if (stickX < -24 || stickX > 24) {
                move += stickX / 8;
            }
            barX = (barX + move) % kWidth;
            if (barX < 0) {
                barX += kWidth;
            }
        }

        uint32_t* pixels = static_cast<uint32_t*>(buffers[currentBuffer]);
        for (int i = 0; i < kWidth * kHeight; i++) {
            pixels[i] = 0xFF0B1222u;
        }
        for (int y = 0; y < kHeight; y++) {
            uint32_t* row = pixels + (y * kWidth);
            for (int w = 0; w < 60; w++) {
                row[(barX + w) % kWidth] = 0xFF00F0FFu;
            }
        }

        sceVideoOutSubmitFlip(videoHandle, currentBuffer, ORBIS_VIDEO_OUT_FLIP_VSYNC, 0);

        OrbisKernelEvent ev;
        int outCount = 0;
        sceKernelWaitEqueue(flipQueue, &ev, 1, &outCount, nullptr);

        currentBuffer = (currentBuffer + 1) % kNumBuffers;
    }
}
