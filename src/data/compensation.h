#pragma once

#include <math.h>

// Temperature offset for a sensor that sits in a warm enclosure.
//
// Inside a closed box the ESP32, the PMS7003 fan and the CO2 lamp heat the air
// the SHT4x/DHT reads, so it reports a few degrees too much. The offset (set
// with the "temp_offset" parameter) is added to every reading.
//
// Humidity is wrong by the same cause: the box air holds as much water as the
// room, but warmer air reads a lower relative humidity. Keeping the water
// vapour pressure constant, RH scales with the ratio of saturation pressures
// (Magnus formula, Sensirion coefficients, valid -45..60 C).

namespace compensation {

// Largest offset accepted, in degrees: anything beyond is a typo, not heat.
constexpr float MAX_TEMP_OFFSET = 20.0f;

inline float saturationVapourPressure(float celsius) {
    return 6.112f * expf(17.62f * celsius / (243.12f + celsius));
}

inline float clampOffset(float offset) {
    if (isnan(offset)) return 0.0f;
    if (offset > MAX_TEMP_OFFSET) return MAX_TEMP_OFFSET;
    if (offset < -MAX_TEMP_OFFSET) return -MAX_TEMP_OFFSET;
    return offset;
}

// Applies `offset` (C) to a raw reading, in place.
inline void apply(float offset, float& temperature, float& humidity) {
    offset = clampOffset(offset);
    if (offset == 0.0f) return;
    float corrected = temperature + offset;
    float rh = humidity * saturationVapourPressure(temperature) /
               saturationVapourPressure(corrected);
    if (rh < 0.0f) rh = 0.0f;
    if (rh > 100.0f) rh = 100.0f;
    temperature = corrected;
    humidity = rh;
}

}  // namespace compensation
