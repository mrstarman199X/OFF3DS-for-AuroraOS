/* C++ runtime probe: string/vector support with Aurora's malloc/free. */
#include <cstddef>
#include <cstdlib>
#include <string>
#include <vector>

void *operator new(std::size_t n) { return std::malloc(n ? n : 1); }
void *operator new[](std::size_t n) { return std::malloc(n ? n : 1); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }

extern "C" int off_cpp_runtime_probe(void) {
    std::vector<std::string> parts;
    parts.emplace_back("OFF");
    parts.emplace_back("AuroraOS");
    const std::string joined = parts[0] + " " + parts[1];
    return static_cast<int>(joined.size());
}
