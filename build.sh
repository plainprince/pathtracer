#!/bin/bash
set -e

echo "🔨 Building Vulkan Pathtracer..."

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Get script directory (project root)
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="$SCRIPT_DIR/build"

echo -e "${BLUE}📁 Project root: $SCRIPT_DIR${NC}"
echo -e "${BLUE}🏗️  Build directory: $BUILD_DIR${NC}"

# Create build directory if it doesn't exist
if [ ! -d "$BUILD_DIR" ]; then
    echo -e "${YELLOW}📂 Creating build directory...${NC}"
    mkdir -p "$BUILD_DIR"
fi

# Change to build directory
cd "$BUILD_DIR"

# Configure with CMake if needed
if [ ! -f "Makefile" ]; then
    echo -e "${YELLOW}⚙️  Configuring with CMake...${NC}"
    cmake ..
fi

# Build the project
echo -e "${YELLOW}🔨 Building project...${NC}"
make -j$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)

# Check if build was successful
if [ $? -eq 0 ]; then
    echo -e "${GREEN}✅ Build successful!${NC}"
else
    echo -e "${RED}❌ Build failed!${NC}"
    exit 1
fi

# Move executables to project root
if [ -f "$BUILD_DIR/pathtracer_graphics" ]; then
    echo -e "${YELLOW}📦 Moving executables to project root...${NC}"
    cp "$BUILD_DIR/pathtracer_graphics" "$SCRIPT_DIR/"
    echo -e "${GREEN}✅ Executable moved: ./pathtracer${NC}"
else
    echo -e "${RED}❌ Executable not found in build directory!${NC}"
    exit 1
fi

# Replace with graphics pipeline version (the future!)
if [ -f "$BUILD_DIR/pathtracer_graphics" ]; then
    cp "$BUILD_DIR/pathtracer_graphics" "$SCRIPT_DIR/"
    # Graphics pipeline is the new default!
    cp "$BUILD_DIR/pathtracer_graphics" "$SCRIPT_DIR/pathtracer"
    echo -e "${GREEN}🚀 Graphics pipeline is now the default: ./pathtracer${NC}"
    echo -e "${GREEN}✅ Graphics version also available as: ./pathtracer_graphics${NC}"
    echo -e "${YELLOW}💡 Graphics pipeline: FAST, STABLE, NO CRASHES!${NC}"
else
    echo -e "${RED}❌ Graphics pathtracer not found!${NC}"
fi

# Create/update compiled shaders directory in project root
SHADER_OUTPUT_DIR="$SCRIPT_DIR/shaders_compiled"
if [ ! -d "$SHADER_OUTPUT_DIR" ]; then
    echo -e "${YELLOW}📂 Creating compiled shaders directory...${NC}"
    mkdir -p "$SHADER_OUTPUT_DIR"
fi

# Copy compiled shaders to project root (if they exist)
if [ -d "$BUILD_DIR/shaders" ]; then
    echo -e "${YELLOW}📋 Copying compiled shaders...${NC}"
    cp "$BUILD_DIR/shaders"/*.spv "$SHADER_OUTPUT_DIR/" 2>/dev/null || true
    echo -e "${GREEN}✅ Compiled shaders copied to: ./shaders_compiled/${NC}"
fi

# Update the pathtracer to look for shaders in the right place
echo -e "${YELLOW}🔧 Updating shader paths...${NC}"

# Create a simple config file or wrapper
cat > "$SCRIPT_DIR/run_pathtracer.sh" << 'EOF'
#!/bin/bash
# Wrapper script to run pathtracer with correct shader paths

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

# Run pathtracer with proper working directory
./pathtracer "$@"
EOF

chmod +x "$SCRIPT_DIR/run_pathtracer.sh"

# Create renders directory if it doesn't exist
if [ ! -d "$SCRIPT_DIR/renders" ]; then
    echo -e "${YELLOW}📂 Creating renders directory...${NC}"
    mkdir -p "$SCRIPT_DIR/renders"
fi

# Print completion message
echo
echo -e "${GREEN}🎉 Build and deployment complete!${NC}"
echo
echo -e "${BLUE}📋 Project structure:${NC}"
echo -e "  ./pathtracer                 ${GREEN}← Main executable${NC}"
echo -e "  ./run_pathtracer.sh          ${GREEN}← Wrapper script${NC}" 
echo -e "  ./shaders_compiled/          ${GREEN}← Compiled shaders${NC}"
echo -e "  ./renders/                   ${GREEN}← Output directory${NC}"
echo -e "  ./models/                    ${GREEN}← 3D models${NC}"
echo -e "  ./build/                     ${YELLOW}← Build files${NC}"
echo
echo -e "${BLUE}🚀 Usage examples:${NC}"
echo -e "  ${GREEN}./pathtracer --scene spheres --samples 128${NC}"
echo -e "  ${GREEN}./pathtracer --model models/suzanne.obj --samples 256${NC}"
echo -e "  ${GREEN}./run_pathtracer.sh --scene triangles --samples 64${NC}"
echo
echo -e "${BLUE}💡 Tips:${NC}"
echo -e "  • Use ${GREEN}--samples 64-512${NC} for good quality"
echo -e "  • Models >1000 triangles use automatic tiled rendering"
echo -e "  • High sample counts (>64) use automatic batched rendering"
echo -e "  • Renders are saved to ${GREEN}./renders/${NC}"
echo
echo -e "${GREEN}Happy pathtracing! 🌟${NC}" 