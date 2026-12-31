#!/bin/bash
# Convert PNG icons from this directory to C files in ../resource/image/
# Uses LVGL v9's LVGLImage.py script (from the sim-side submodule).

cd "$(dirname "$0")" || exit 1

LVGL_CONV="../../sim/third_party/lvgl/scripts/LVGLImage.py"
ASSETS_DIR="."
OUTPUT_DIR="../resource/image"
CF="ARGB8888"

# Mapping: Chinese filename -> English resource name
declare -A MAP
MAP[bicycle.png]=bicycle
MAP[battery.png]=battery
MAP[brightness.png]=brightness
MAP[clock.png]=clock
MAP[compass.png]=compass
MAP[map_location.png]=map_location
MAP[battery_info.png]=battery_info
MAP[storage.png]=storage
MAP[gyroscope.png]=gyroscope
MAP[system_info.png]=system_info
MAP[路程.png]=trip
MAP[arrow.png]=gps_arrow_default
MAP[arrow2.png]=gps_arrow_dark
MAP[arrow3.png]=gps_arrow_light
MAP[satellite.png]=satellite
MAP[定位.png]=locate
MAP[start.png]=start
MAP[菜单.png]=menu
MAP[pause.png]=pause
MAP[stop.png]=stop
MAP[原点.png]=origin_point
MAP[信息.png]=info
MAP[settings.png]=settings

mkdir -p "$OUTPUT_DIR"

converted=0
skipped=0
for cn_name in "${!MAP[@]}"; do
    en_name="${MAP[$cn_name]}"
    input="$ASSETS_DIR/$cn_name"

    if [ ! -f "$input" ]; then
        echo "  [SKIP] $cn_name -> $en_name (not found)"
        skipped=$((skipped + 1))
        continue
    fi

    echo "  [CONV] $cn_name -> $en_name"
    python3 "$LVGL_CONV" \
        --ofmt C \
        --cf "$CF" \
        --output "$OUTPUT_DIR" \
        --name "$en_name" \
        "$input" > /dev/null 2>&1

    if [ $? -eq 0 ]; then
        converted=$((converted + 1))
    else
        echo "  [FAIL] $cn_name"
    fi
done

echo ""
echo "Done: $converted converted, $skipped skipped."
