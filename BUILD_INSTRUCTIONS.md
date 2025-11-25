# 🔨 Build Instructions

## Quick Start

**One-command build and deploy:**
```bash
./build_and_deploy.sh
```

This will:
- ✅ Build the entire project
- ✅ Move executable to project root
- ✅ Copy compiled shaders to `./shaders_compiled/`
- ✅ Create wrapper script
- ✅ Set up output directories

## Project Structure After Build

```
pathtracer/
├── pathtracer                 ← Main executable
├── run_pathtracer.sh          ← Wrapper script  
├── shaders_compiled/          ← Compiled shaders (.spv files)
├── renders/                   ← Output images
├── models/                    ← 3D models (.obj files)
├── shaders/                   ← Source shaders (.comp files)
├── src/                       ← C++ source code
├── build/                     ← Build artifacts
└── build_and_deploy.sh        ← Build script
```

## Usage Examples

**Run from project root:**
```bash
# Sphere scene with 128 samples
./pathtracer --scene spheres --samples 128

# Load OBJ model with 256 samples  
./pathtracer --model models/suzanne.obj --samples 256

# Triangle scene with 64 samples
./pathtracer --scene triangles --samples 64
```

**Using wrapper script:**
```bash
./run_pathtracer.sh --scene spheres --samples 512
```

## Performance Tips

- **64-512 samples**: Good quality range
- **Models >1000 triangles**: Automatic tiled rendering
- **Samples >64**: Automatic batched rendering for memory efficiency
- **Memory optimized**: No more VK_ERROR_OUT_OF_DEVICE_MEMORY!

## Manual Build (if needed)

```bash
mkdir -p build
cd build
cmake ..
make -j$(nproc)
```

## Troubleshooting

**Shader not found errors:**
- Run `./build_and_deploy.sh` to ensure shaders are properly compiled and copied

**Missing executable:**
- Check that build completed successfully
- Executable should be in project root after running build script

**Segmentation fault on exit:**
- This is a known cleanup issue that doesn't affect rendering
- Images are saved successfully before the crash

## Features

✅ **Progressive pathtracing** with Russian roulette  
✅ **Sphere and triangle intersection**  
✅ **OBJ model loading** with auto-scaling  
✅ **Tiled rendering** for large models  
✅ **Batched sampling** for memory efficiency  
✅ **Multiple materials** (diffuse, metallic, emissive)  
✅ **Automatic gamma correction**  
✅ **PNG and PPM output** 