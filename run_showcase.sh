#!/bin/bash

echo "🎨 Running Pathtracer Material Showcase Scene 🎨"
echo "Featuring:"
echo "- Suzanne the Blender monkey (OBJ loading)"
echo "- Polished copper metal (Suzanne)"
echo "- Clear glass with slight green tint"
echo "- Colored glass with blue absorption"
echo "- Frosted glass with volume scattering"
echo "- Subsurface scattering (marble/wax-like)"
echo "- Rough dielectric (ceramic)"
echo "- Brushed metal"
echo "- Multiple light sources"
echo ""

# Build if needed
if [ ! -f "pathtracer_graphics" ]; then
    echo "Building pathtracer..."
    ./build.sh
fi

# Run the showcase scene
echo "Running showcase scene with graphics pipeline..."
./pathtracer_graphics --scene showcase --samples 64 --bounces 10

echo ""
echo "Showcase render complete! Check renders/showcase_graphics.png"
echo ""
echo "You can also try different quality settings:"
echo "  ./pathtracer_graphics --scene showcase --samples 128 --bounces 12                    # Higher quality"
echo "  ./pathtracer_graphics --scene showcase --width 1920 --height 1080 --samples 64      # HD resolution"
echo "  ./pathtracer_graphics --scene showcase --width 3840 --height 2160 --samples 32      # 4K resolution"
echo "  ./pathtracer_graphics --scene showcase --width 400 --height 400 --samples 128       # Square, high quality"
echo "  ./pathtracer_graphics --scene showcase --realtime                                    # Real-time preview" 