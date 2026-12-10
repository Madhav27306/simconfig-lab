#include "format.hpp"

#include <iomanip>
#include <sstream>

namespace simconfig {
namespace internal {

std::string FormatDouble(double value) {
  std::ostringstream out;
  out.setf(std::ios::fixed);
  out << std::setprecision(4) << value;
  std::string text = out.str();
  if (text.find('.') != std::string::npos) {
    while (!text.empty() && text.back() == '0') {
      text.pop_back();
    }
    if (!text.empty() && text.back() == '.') {
      text.pop_back();
    }
  }
  if (text == "-0") {
    text = "0";
  }
  return text;
}

std::string QuoteString(std::string_view text) {
  std::string out;
  out.reserve(text.size() + 2);
  out.push_back('"');
  for (const char ch : text) {
    if (ch == '\\' || ch == '"') {
      out.push_back('\\');
    }
    out.push_back(ch);
  }
  out.push_back('"');
  return out;
}

const char* ActorTypeName(v1::ActorType type) {
  switch (type) {
    case v1::ACTOR_TYPE_VEHICLE:
      return "vehicle";
    case v1::ACTOR_TYPE_PEDESTRIAN:
      return "pedestrian";
    case v1::ACTOR_TYPE_CYCLIST:
      return "cyclist";
    case v1::ACTOR_TYPE_STATIC_OBSTACLE:
      return "static obstacle";
    case v1::ACTOR_TYPE_UNSPECIFIED:
    default:
      return "unspecified";
  }
}

const char* SensorTypeName(v1::SensorType type) {
  switch (type) {
    case v1::SENSOR_TYPE_CAMERA:
      return "camera";
    case v1::SENSOR_TYPE_LIDAR:
      return "lidar";
    case v1::SENSOR_TYPE_RADAR:
      return "radar";
    case v1::SENSOR_TYPE_IMU:
      return "imu";
    case v1::SENSOR_TYPE_GNSS:
      return "gnss";
    case v1::SENSOR_TYPE_UNSPECIFIED:
    default:
      return "unspecified";
  }
}

const char* WeatherName(v1::Weather weather) {
  switch (weather) {
    case v1::WEATHER_CLEAR:
      return "clear";
    case v1::WEATHER_CLOUDY:
      return "cloudy";
    case v1::WEATHER_RAIN:
      return "rain";
    case v1::WEATHER_FOG:
      return "fog";
    case v1::WEATHER_SNOW:
      return "snow";
    case v1::WEATHER_UNSPECIFIED:
    default:
      return "unspecified";
  }
}

}  // namespace internal
}  // namespace simconfig
