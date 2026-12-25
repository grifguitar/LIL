#include <cstdlib>

int main() {
    void* volatile leaked = std::malloc(64);
    if (leaked == nullptr) {
        return 1;
    }
    leaked = nullptr;
    return 0;
}
