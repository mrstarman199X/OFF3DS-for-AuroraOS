/* Minimal C++ build probe: STL containers backed by Aurora's malloc/free. */
#include <cstddef>
#include <cstdlib>
#include <vector>

void *operator new(std::size_t n) { return std::malloc(n ? n : 1); }
void *operator new[](std::size_t n) { return std::malloc(n ? n : 1); }
void operator delete(void *p) noexcept { std::free(p); }
void operator delete[](void *p) noexcept { std::free(p); }
void operator delete(void *p, std::size_t) noexcept { std::free(p); }
void operator delete[](void *p, std::size_t) noexcept { std::free(p); }

extern "C" int off_cpp_runtime_probe(void) {
    std::vector<int> values;
    values.push_back(79);
    values.push_back(70);
    values.push_back(70);
    return values[0] + values[1] + values[2];
}
