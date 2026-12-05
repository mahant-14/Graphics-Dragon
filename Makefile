CC=g++

OPENGLLIB= -lGL
GLEWLIB= -lGLEW
GLFWLIB = -lglfw
LIBS=$(OPENGLLIB) $(GLEWLIB) $(GLFWLIB)
LDFLAGS=-L/usr/local/lib 
CPPFLAGS=-I/usr/local/include -I./

BIN=dragon
SRCS=dragon.cpp gl_framework.cpp shader_util.cpp hierarchy_node.cpp shapes.cpp spine.cpp wing.cpp membrane.cpp leg.cpp textures.cpp body.cpp anim.cpp keyframes.cpp particles.cpp sky.cpp
INCLUDES=gl_framework.hpp shader_util.hpp hierarchy_node.hpp shapes.hpp spine.hpp wing.hpp membrane.hpp leg.hpp textures.hpp dragon.hpp body.hpp anim.hpp keyframes.hpp stb_image_write.h particles.hpp sky.hpp

all: $(BIN)

$(BIN): $(SRCS) $(INCLUDES)
	$(CC) -O2 $(CPPFLAGS) $(SRCS) -o $(BIN) $(LDFLAGS) $(LIBS)

clean:
	rm -f *~ *.o $(BIN)

video:
	ffmpeg -y -framerate 60 -i frames/frame-%05d.png -vf "pad=ceil(iw/2)*2:ceil(ih/2)*2" -c:v libx264 -pix_fmt yuv420p -crf 18 dragon.mp4

.PHONY: all clean video
