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
    output << ScreensaverT::kGridMetadata.area << ";";
    std::cout << "Saving tile area size: " << ScreensaverT::kGridMetadata.area << std::endl;
    return 0;
}