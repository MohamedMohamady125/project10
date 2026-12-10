# ============================================================================
# Makefile - CST-310 Project 10 (Advanced Shaders 2 - final project)
#
#   make          build the 'project10' executable
#   make run      build, then run from the project root (so shaders/ and
#                 textures/ paths resolve correctly)
#   make shots    build, then write the four screenshots into screenshots/
#   make tour     build, then record the fly-through to project10_tour.mp4
#   make clean    remove the executable
#
# Toolchain matches the CST-310 examples: GLFW (window/input) + GLEW (GL entry
# points). Install them first:
#   macOS:  brew install glfw glew          (ffmpeg too, for 'make tour')
#   Linux:  sudo apt install build-essential libglfw3-dev libglew-dev ffmpeg
# ============================================================================

UNAME := $(shell uname)
CXX      := clang++
CXXFLAGS := -std=c++11 -Wall -O2
INCLUDES :=
LIBS :=

ifeq ($(UNAME), Darwin)
  BREW := $(shell brew --prefix)
  INCLUDES := -I$(BREW)/include
  LIBS := -L$(BREW)/lib -lglfw -lGLEW -framework OpenGL
  CXXFLAGS += -Wno-deprecated-declarations
else
  LIBS := -lglfw -lGLEW -lGL
endif

project10: src/main.cpp src/Shader.h src/stb_image.h src/stb_image_write.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) src/main.cpp -o project10 $(LIBS)

run: project10
	./project10

shots: project10
	./project10 --shot

tour: project10
	./project10 --tour project10_tour.mp4

clean:
	rm -f project10
