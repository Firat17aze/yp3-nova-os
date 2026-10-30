"""Generate src/lv_conf.h from the LVGL v8.0.2 template with NOVA OS settings.
Usage: py -I make_lv_conf.py <lvgl_dir> <out_lv_conf.h>
"""
import re
import sys

SETTINGS = {
    "LV_COLOR_DEPTH": "16",
    "LV_COLOR_16_SWAP": "0",
    "LV_MEM_SIZE": "(48U * 1024U)",
    "LV_DISP_DEF_REFR_PERIOD": "20",
    "LV_INDEV_DEF_READ_PERIOD": "20",
    "LV_DPI_DEF": "100",
    "LV_USE_LOG": "0",
    "LV_USE_ASSERT_STYLE": "0",
    "LV_USE_PERF_MONITOR": "0",
    "LV_USE_MEM_MONITOR": "0",
    "LV_FONT_MONTSERRAT_10": "1",
    "LV_FONT_MONTSERRAT_12": "1",
    "LV_FONT_MONTSERRAT_14": "1",
    "LV_FONT_MONTSERRAT_16": "1",
    "LV_FONT_MONTSERRAT_20": "1",
    "LV_FONT_MONTSERRAT_28": "1",
    "LV_FONT_DEFAULT": "&lv_font_montserrat_12",
    "LV_USE_THEME_DEFAULT": "1",
    "LV_THEME_DEFAULT_DARK": "1",
}


def main():
    src = open(f"{sys.argv[1]}/lv_conf_template.h", encoding="utf-8").read()
    src = src.replace("#if 0 /*Set it to \"1\" to enable content*/", "#if 1", 1)
    for k, v in SETTINGS.items():
        src, n = re.subn(rf"(#\s*define\s+{k}\s+)(\S.*?)(\s*(/\*.*)?)$", rf"\g<1>{v}\3", src, count=1, flags=re.M)
        if not n:
            print("missing", k)
    open(sys.argv[2], "w", encoding="utf-8").write(src)
    print("ok", sys.argv[2])


if __name__ == "__main__":
    main()
