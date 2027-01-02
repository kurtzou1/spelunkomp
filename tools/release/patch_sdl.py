#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp.
#
# The changes the releases make to SDL's source (lib.sh's sdl_source runs it on the unpacked archive):
#
# Razer's Panthera arcade sticks get no rumble and light packets. They have neither, and the PS4 one never answers the
# packet SDL's PS4 driver sends as it opens a stick, so the write waits until Linux gives up on it, 5 seconds: SDL reads
# nothing from the stick until then, and a program that ends sooner waits for it. SDL leaves the Victrix FS Pro out for
# the same reason, and this adds to its list.
#
# On Android, a window's surface lost as the app goes to the background is let go once. SDL lets it go to make another, which
# fails as there is no window by then, and keeps it as if it were there: let go again with the window, it crashes the app. It
# takes a second picture before the app is told that it goes, so it comes at 120 Hz.
#
# Nothing else changes: the same drivers, buttons and names.
#   tools/release/patch_sdl.py path/to/SDL3-source
import os
import sys

CHANGES = [
    ("src/joystick/hidapi/SDL_hidapi_ps4.c", """    device->joystick_type = joystick_type;
    device->type = SDL_GAMEPAD_TYPE_PS4;
""", """    // (spelunkomp: tools/release/patch_sdl.py)
    if (device->vendor_id == USB_VENDOR_RAZER &&
        (device->product_id == USB_PRODUCT_RAZER_PANTHERA ||
         device->product_id == USB_PRODUCT_RAZER_PANTHERA_EVO)) {
        ctx->vibration_supported = false;
        ctx->effects_supported = false;
    }

"""),
    ("src/gpu/vulkan/SDL_gpu_vulkan.c", """        if (!videoDevice->Vulkan_CreateSurface(
                videoDevice,
                windowData->window,
                renderer->instance,
                NULL, // FIXME: VAllocationCallbacks
                &windowData->surface)) {
            SET_STRING_ERROR_AND_RETURN("Failed to recreate Vulkan surface!", false);
""", """        windowData->surface = VK_NULL_HANDLE; // (spelunkomp: tools/release/patch_sdl.py)
"""),
]

# (each put before the text it goes with)
for name, old, new in CHANGES:
    path = os.path.join(sys.argv[1], name)
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    if new in text:
        continue
    if text.count(old) != 1:
        sys.exit("patch_sdl.py: %s is not as expected: look at the change again for this SDL" % path)
    with open(path, "w", encoding="utf-8", newline="") as f:
        f.write(text.replace(old, new + old))
