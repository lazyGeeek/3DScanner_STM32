#include <iostream>
#include <filesystem>
#include <stdexcept>

#include "core/engine.hpp"

int main( int argc, char* argv[] )
{
    try
    {
        std::filesystem::path parentPath = std::filesystem::path( argv[0] ).parent_path();
        Visualizer::Core::Engine engine( parentPath );
        engine.run();
    }
    catch( std::exception& ex )
    {
        std::cout << "ERROR: " << ex.what() << std::endl;
        return -1;
    }

    return 0;
}
