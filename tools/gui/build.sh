#!/bin/sh
# Build F4A Studio (Linux). Needs libsdl2-dev and OpenGL headers.
cd "$(dirname "$0")" || exit 1
IM=third_party/imgui
g++ -std=c++17 -O2 -Wall -Wno-unused-result $(sdl2-config --cflags) -I$IM -I$IM/backends -o f4a_studio \
  f4a_studio.cpp $IM/imgui.cpp $IM/imgui_draw.cpp $IM/imgui_tables.cpp $IM/imgui_widgets.cpp \
  $IM/backends/imgui_impl_sdl2.cpp $IM/backends/imgui_impl_opengl3.cpp $(sdl2-config --libs) -lGL
