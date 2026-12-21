#include <iostream>

#include "assets.h"

int main(int argc, char **argv)
{
    if (argc != 3) {
        std::cerr << "Usage: vitanum-import ROM DESTINATION\n";
        return 2;
    }

    try {
        char error[1024] = {};
        if (!Vitanum_ImportGameData(argv[1], argv[2], error, sizeof(error))) {
            std::cerr << "Asset import failed. " << error << '\n';
            return 1;
        }
        std::cout << "Original game resources imported successfully.\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "Asset import failed. " << error.what() << '\n';
        return 1;
    }
}
