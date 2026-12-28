/*
 * SPDX-FileCopyrightText: 2026 M5Stack Technology CO LTD
 *
 * SPDX-License-Identifier: MIT
 */
#include "hal.h"
#include <mooncake_log.h>

static const std::string_view _tag = "HAL-OTA";

bool Hal::updateFirmware(std::function<void(std::string_view)> onLog)
{
    // Firmware OTA is disabled in this build. Update over USB instead.
    mclog::tagWarn(_tag, "firmware OTA is disabled in this build");
    if (onLog) {
        onLog("Firmware OTA is disabled in this build (update over USB)");
    }
    return false;
}
