#include "windows_app_runtime.hpp"

int main() {
    if (FAILED(initializeWindowsAppRuntime()))
        return 1;
    MddBootstrapShutdown();
    return 0;
}
