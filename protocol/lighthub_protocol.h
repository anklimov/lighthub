#pragma once

/*
 * Firmware-side path for the canonical protocol header.
 *
 * The canonical header lives inside the ESPHome component so the component
 * is self-contained when ESPHome copies it into a build tree. LightHub
 * firmware includes this path; protocol tests use the same wrapper.
 */
#include "../esphome/components/lighthub/lighthub_protocol.h"
