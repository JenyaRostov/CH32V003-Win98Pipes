#include <iostream>
#include <string>
#include <fstream>
#include "../pipes_screensaver.hpp"
#include "../screensaver_config.hpp"
int main(int argc, char** argv) {
    if (argc < 2) {
        std::cout << "Usage: " << argv[0] << " <output_hpp>" << std::endl;
        return -1;
    }
    std::string output_hpp = argv[1];

    std::ofstream output(output_hpp);
    output << "constexpr static u32 kTileWidth = " << static_cast<int>(ScreensaverT::kGridMetadata.width) << ";\n";
    output << "constexpr static u32 kTileArea = " << ScreensaverT::kGridMetadata.area << ";\n";
    output << "constexpr static u32 kTileHeight = " << static_cast<int>(ScreensaverT::kGridMetadata.height) << ";\n";
    std::cout << "Saving tile size: " << ScreensaverT::kGridMetadata.area << std::endl;
    std::cout << "Saving tile width: " << static_cast<int>(ScreensaverT::kGridMetadata.width) << std::endl;
    std::cout << "Saving tile height: " << static_cast<int>(ScreensaverT::kGridMetadata.height) << std::endl;
    return 0;
}