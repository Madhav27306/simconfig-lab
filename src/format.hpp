#pragma once

#include <string>
#include <string_view>

#include "simconfig/v1/scenario.pb.h"

namespace simconfig {
namespace internal {

std::string FormatDouble(double value);
std::string QuoteString(std::string_view text);
const char* ActorTypeName(v1::ActorType type);
const char* SensorTypeName(v1::SensorType type);
const char* WeatherName(v1::Weather weather);

}  // namespace internal
}  // namespace simconfig
