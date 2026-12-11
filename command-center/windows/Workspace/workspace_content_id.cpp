#include "workspace_create.hpp"
#include <iostream>

int wmain(int argc, wchar_t **argv) {
    if (argc != 2) {
        std::cerr << "Usage: workspace-content-id TEMPLATE\n";
        return 1;
    }
    try {
        std::cout << workspaceContentId(argv[1]) << '\n';
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
