import glob
import os
import re
import subprocess
import shutil
# import threading

from zipfile import ZipFile

script_dir = os.path.dirname(os.path.abspath(__file__))
temp_dir = os.path.join(script_dir, "temp")
bins_dir = os.path.join(script_dir, "../bins")
include_dir = os.path.join(script_dir, "../include")
libs_dir = os.path.join(script_dir, "../libs")

def delete_temp_folder():
    if os.path.exists(temp_dir):
        shutil.rmtree(temp_dir)

def delete_libs_folders():
    if os.path.exists(bins_dir):
        shutil.rmtree(bins_dir)
    
    if os.path.exists(include_dir):
        shutil.rmtree(include_dir)

    if os.path.exists(libs_dir):
        shutil.rmtree(libs_dir)

def copy_libs(source: str):
    for path in glob.glob(source + '/**', recursive=True):
        if os.path.isfile(path):
            if re.search('.(lib|dylib|so)$', path):
                shutil.copy(path, libs_dir)
            elif re.search('.(pdb|dll|a)$', path):
                shutil.copy(path, bins_dir)

def assimp_build():
    print("\n============================================================================")
    print("Start Building Assimp")
    print("============================================================================\n")

    assimp_dir = os.path.join(temp_dir, "assimp-5.3.1")
    assimp_build_dir = os.path.join(assimp_dir, "build")

    with ZipFile(os.path.join(script_dir, "assimp-5.3.1.zip"), "r") as assimp_zip:
        assimp_zip.extractall(temp_dir)

        subprocess.run('cmake ' + assimp_dir + ' -B' + assimp_build_dir + ' \
                        -DASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT=OFF  \
                        -DASSIMP_BUILD_ALL_EXPORTERS_BY_DEFAULT=OFF \
                        -DASSIMP_BUILD_ASSIMP_TOOLS=OFF \
                        -DASSIMP_BUILD_TESTS=OFF \
                        -DASSIMP_BUILD_FBX_IMPORTER=ON \
                        -DASSIMP_BUILD_OBJ_IMPORTER=ON \
                        -DASSIMP_BUILD_ZLIB=ON \
                        -DASSIMP_LIBRARY_SUFFIX="" \
                        -DASSIMP_INJECT_DEBUG_POSTFIX=OFF \
                        -DBUILD_SHARED_LIBS=ON \
                        -DCMAKE_DEBUG_POSTFIX=""')
        subprocess.run('cmake --build ' + assimp_build_dir)

        print("Copying include files")
        
        shutil.copytree(os.path.join(assimp_dir, "include"), include_dir,  dirs_exist_ok=True)
        shutil.copytree(os.path.join(assimp_build_dir, "include"), include_dir,  dirs_exist_ok=True)

        print("Copying libraries")

        copy_libs(assimp_build_dir)

    print("\n============================================================================")
    print("Finish Building Assimp")
    print("============================================================================\n")

def sdl_build():
    print("\n============================================================================")
    print("Start Building SDL2")
    print("============================================================================\n")

    sdl_dir = os.path.join(temp_dir, "SDL2-2.28.5")
    sdl_build_dir = os.path.join(sdl_dir, "build")

    with ZipFile(os.path.join(script_dir, "SDL2-2.28.5.zip"), "r") as sdl_zip:
        sdl_zip.extractall(temp_dir)

        subprocess.run('cmake ' + sdl_dir + ' -B' + sdl_build_dir + ' \
                        -DSDL2_DISABLE_INSTALL=ON \
                        -DSDL2_DISABLE_UNINSTALL=ON \
                        -DSDL_TEST=OFF \
                        -DSDL_SHARED=ON \
                        -DSDL_STATIC=OFF \
                        -DCMAKE_DEBUG_POSTFIX=""')
        subprocess.run('cmake --build ' + sdl_build_dir + ' --config Release')

        print("Copying include files")

        shutil.copytree(os.path.join(sdl_dir, "include"), os.path.join(include_dir, "SDL2"),  dirs_exist_ok=True)

        path = os.path.join(sdl_build_dir, "include-config-")
        if (len(os.listdir(path))):
            shutil.copytree(path, include_dir,  dirs_exist_ok=True)
        else:
            path = os.path.join(sdl_build_dir, "include-config-release")
            if (len(os.listdir(path))):
                shutil.copytree(path, include_dir,  dirs_exist_ok=True)

        print("Copying libraries")
        copy_libs(sdl_build_dir)

    print("\n============================================================================")
    print("Finish Building SDL2")
    print("============================================================================\n")

def glew_build():
    print("\n============================================================================")
    print("Start Building GLEW")
    print("============================================================================\n")

    glew_dir = os.path.join(temp_dir, "glew-2.2.0/build/cmake")
    glew_build_dir = os.path.join(temp_dir, "glew-2.2.0/new_build")

    with ZipFile(os.path.join(script_dir, "glew-2.2.0.zip"), "r") as glew_zip:
        glew_zip.extractall(temp_dir)

        subprocess.run('cmake ' + glew_dir + ' -B' + glew_build_dir + ' \
                        -DBUILD_UTILS=OFF \
                        -DBUILD_SHARED_LIBS=OFF')
        subprocess.run('cmake --build ' + glew_build_dir + ' --config Release')

        print("Copying include files")

        shutil.copytree(os.path.join(temp_dir, "glew-2.2.0/include"), include_dir,  dirs_exist_ok=True)

        print("Copying libraries")
        copy_libs(os.path.join(glew_build_dir, "lib/Release"))
        copy_libs(os.path.join(glew_build_dir, "bin/Release"))

    print("\n============================================================================")
    print("Finish Building GLEW")
    print("============================================================================\n")

def glm_unpack():
    print("\n============================================================================")
    print("Unpacking GLM")
    print("============================================================================\n")

    with ZipFile(os.path.join(script_dir, "glm-0.9.9.8.zip"), "r") as glm_zip:
        glm_zip.extractall(temp_dir)
        shutil.copytree(os.path.join(temp_dir, "glm/glm"), os.path.join(include_dir, "glm"),  dirs_exist_ok=True)

def imgui_unpack():
    print("\n============================================================================")
    print("Unpacking ImGui")
    print("============================================================================\n")

    with ZipFile(os.path.join(script_dir, "imgui.zip"), "r") as imgui_zip:
        imgui_zip.extractall(temp_dir)
        imgui_dir = os.path.join(temp_dir, "imgui-docking")
        imgui_include_dir = os.path.join(include_dir, "imgui")
        shutil.copytree(os.path.join(imgui_dir, "backends"), os.path.join(imgui_include_dir, "backends"),  dirs_exist_ok=True)

        for path in glob.glob(imgui_dir + '/**', recursive=False):
            if os.path.isfile(path):
                if re.search('.(c??|h??|inl)$', path):
                    shutil.copy2(path, imgui_include_dir, follow_symlinks=False)

def nlohmann_unpack():
    print("\n============================================================================")
    print("Unpacking Nlohmann JSON")
    print("============================================================================\n")

    with ZipFile(os.path.join(script_dir, "nlohmann.zip"), "r") as nlohmann_zip:
        nlohmann_zip.extractall(temp_dir)
        shutil.copytree(os.path.join(temp_dir, "nlohmann"), os.path.join(include_dir, "nlohmann"),  dirs_exist_ok=True)

def main():
    try:
        print("\n============================================================================")
        print("Creating directories")
        print("============================================================================\n")

        delete_temp_folder()
        delete_libs_folders()

        os.mkdir(temp_dir)
        os.mkdir(bins_dir)
        os.mkdir(include_dir)
        os.mkdir(libs_dir)

        # assimp_build()
        sdl_build()
        glew_build()
        glm_unpack()
        imgui_unpack()
        nlohmann_unpack()

        # Implementation for later. Output is mess, need to change later
        # assimp_build_thread = threading.Thread(target=assimp_build, name='assimp_build')
        # assimp_build_thread.start()

        # sdl_build_thread = threading.Thread(target=sdl_build, name='sdl_build')
        # sdl_build_thread.start()

        # glew_build_thread = threading.Thread(target=glew_build, name='glew_build')
        # glew_build_thread.start()

        # glm_unpack_thread = threading.Thread(target=glm_unpack, name='glm_unpack')
        # glm_unpack_thread.start()
        
        # assimp_build_thread.join()
        # sdl_build_thread.join()
        # glew_build_thread.join()
        # glm_unpack_thread.join()

    except Exception as e:
        print(f"An error occurred: {e}")
        delete_libs_folders()

    finally:
        delete_temp_folder()

if __name__ == '__main__':
    main()