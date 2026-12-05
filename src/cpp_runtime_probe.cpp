/* C++ runtime integration probe. Kept tiny; this is a build check, not the game engine. */
#include <string>
#include <vector>
#include <cstdint>

extern "C" int off_cpp_runtime_probe(void) {
    std::vector<std::string> parts;
    parts.emplace_back("OFF");
    parts.emplace_back("AuroraOS");
    const std::string joined = parts[0] + " " + parts[1];
    return static_cast<int>(joined.size());
}
