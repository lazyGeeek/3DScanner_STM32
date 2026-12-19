"""Prepares the Visualizer's third-party code.

The libraries come from the submodules in external/, each with its own
dependency script:

  external/Window  builds SDL3            -> external/Window/thirdparty
  external/UI      unpacks Dear ImGui     -> external/UI/thirdparty
  external/OpenGL  builds GLEW, unpacks glm and stb -> external/OpenGL/thirdparty

This script runs them in turn and checks what each one produced. It exits with
a non-zero code when a step fails. Run 'git submodule update --init' first.
"""

import os
import subprocess
import sys

script_dir = os.path.dirname(os.path.abspath(__file__))
project_dir = os.path.dirname(script_dir)
external_dir = os.path.join(project_dir, "external")

# (submodule, files its script must produce, extra environment)
SUBMODULES = [
    ("Window", ["thirdparty/include/SDL3/SDL.h"], {}),
    ("UI", ["thirdparty/include/imgui/imgui.h"], {}),
    # GLEW 2.2.0 asks for CMake 2.8 compatibility, which CMake 4 refuses
    # unless a minimum policy version is given.
    ("OpenGL", ["thirdparty/include/GL/glew.h", "thirdparty/include/glm/glm.hpp"],
     {"CMAKE_POLICY_VERSION_MINIMUM": "3.5"}),
]


def banner(text: str):
    print("\n============================================================================")
    print(text)
    print("============================================================================\n")


def build_submodule(name: str, outputs: list[str], extra_env: dict[str, str]):
    module_dir = os.path.join(external_dir, name)
    script = os.path.join(module_dir, "thirdparty", "build_dependencies.py")

    if not os.path.isfile(script):
        raise RuntimeError(
            f"{script} is missing: run 'git submodule update --init' from the repository root")

    banner(f"Start Building {name} Dependencies")
    env = dict(os.environ, **extra_env)
    subprocess.run([sys.executable, script], cwd=module_dir, env=env, check=True)

    missing = [path for path in outputs if not os.path.exists(os.path.join(module_dir, path))]
    if missing:
        raise RuntimeError(f"{name}: the dependency script did not produce {', '.join(missing)}")

    banner(f"Finish Building {name} Dependencies")


def main() -> int:
    try:
        for name, outputs, extra_env in SUBMODULES:
            build_submodule(name, outputs, extra_env)
    except (OSError, RuntimeError, subprocess.CalledProcessError) as e:
        print(f"An error occurred: {e}")
        return 1

    return 0


if __name__ == '__main__':
    sys.exit(main())
