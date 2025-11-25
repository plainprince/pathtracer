#!/usr/bin/env python3
import sys
from PIL import Image
import numpy as np

def analyze_image(image_path):
    print(f"Analyzing image: {image_path}")
    
    try:
        img = Image.open(image_path)
        img_array = np.array(img)
        
        print(f"Image size: {img.size}")
        print(f"Image mode: {img.mode}")
        
        # Convert to RGB if needed
        if img.mode != 'RGB':
            img = img.convert('RGB')
            img_array = np.array(img)
        
        # Count white pixels (very close to white)
        white_threshold = 250
        white_pixels = np.sum((img_array[:,:,0] >= white_threshold) & 
                             (img_array[:,:,1] >= white_threshold) & 
                             (img_array[:,:,2] >= white_threshold))
        
        total_pixels = img_array.shape[0] * img_array.shape[1]
        white_percentage = (white_pixels / total_pixels) * 100
        
        print(f"White pixels (>={white_threshold}): {white_pixels}/{total_pixels} ({white_percentage:.1f}%)")
        
        # Find unique colors (sample)
        unique_colors = set()
        h, w, c = img_array.shape
        
        # Sample every 10th pixel to avoid too much data
        for i in range(0, h, 10):
            for j in range(0, w, 10):
                r, g, b = img_array[i, j]
                unique_colors.add((r, g, b))
        
        print(f"Sample of unique colors (every 10th pixel):")
        sorted_colors = sorted(list(unique_colors))
        for i, color in enumerate(sorted_colors[:20]):  # Show first 20
            r, g, b = color
            print(f"  RGB({r:3d}, {g:3d}, {b:3d})")
            if i >= 19 and len(sorted_colors) > 20:
                print(f"  ... and {len(sorted_colors) - 20} more colors")
                break
                
        # Check for brown/rusty colors (around 0.6, 0.4, 0.3 normalized)
        brown_r = int(0.6 * 255)  # ~153
        brown_g = int(0.4 * 255)  # ~102  
        brown_b = int(0.3 * 255)  # ~76
        
        brown_tolerance = 30
        brown_pixels = np.sum(
            (np.abs(img_array[:,:,0] - brown_r) <= brown_tolerance) &
            (np.abs(img_array[:,:,1] - brown_g) <= brown_tolerance) &
            (np.abs(img_array[:,:,2] - brown_b) <= brown_tolerance)
        )
        brown_percentage = (brown_pixels / total_pixels) * 100
        
        print(f"Brown/rusty pixels (near {brown_r},{brown_g},{brown_b}): {brown_pixels}/{total_pixels} ({brown_percentage:.1f}%)")
        
        return white_percentage > 50  # Return True if more than 50% white
        
    except Exception as e:
        print(f"Error analyzing image: {e}")
        return False

if __name__ == "__main__":
    if len(sys.argv) != 2:
        print("Usage: python3 analyze_image.py <image_path>")
        sys.exit(1)
        
    is_mostly_white = analyze_image(sys.argv[1])
    print(f"\nResult: Image is {'mostly WHITE' if is_mostly_white else 'properly COLORED'}") 