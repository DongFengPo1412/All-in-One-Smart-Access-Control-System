"""Run both STM32 delete pages with a simulated display and key sequence."""
import argparse
from pathlib import Path
import subprocess
import tempfile


def fixture():
    src = Path(__file__).resolve().parents[1] / 'STM32_Project/Core/Src/main.c'
    menu = src.read_text(encoding='gb18030').split('/* USER CODE END 3 */')[0]
    pages = menu[menu.rindex('case 4:'):menu.rindex('break;') + len('break;')]
    return r"""
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#define CHECK(x) do { if (!(x)) { puts(#x); exit(1); } } while (0)
enum { ACCESS_SLOT_COUNT=4, HAL_OK=0 };
int ID_select, keynum, menu_page, fingerprint_ready=1, card_store_status, cards;
int visible, actions, next, finish, expected;
void HAL_Delay(int ms) {}
void OLED_Clear(void) { visible=-1; }
void OLED_ShowString(int row,int col,const char* s) {}
void OLED_ShowNum(int row,int col,int value,int digits) {
    CHECK(row==3 && col==6 && digits==1);
    visible=value;
}
int Key_Scan(void) {
    CHECK(visible==ID_select);
    if (next>0) { --next; return 1; }
    return finish;
}
int cards_store(int *store,int slot,void *value) {
    CHECK(slot==visible && slot==expected && !value);
    ++actions;
    return HAL_OK;
}
int Del_FR(void) { CHECK(ID_select==visible && ID_select==expected); ++actions; return 0; }
const char* delete_status(int ack) { return "success"; }
void run(int page) {
    switch(page) {
""" + pages + r"""
    }
}
int main(void) {
    for (int page=4;page<=5;page++)
        for (int n=0;n<=4;n++)
            for (finish=2;finish<=4;finish++) {
                actions=ID_select=0;
                next=n;
                expected=n%ACCESS_SLOT_COUNT;
                run(page);
                CHECK(actions==(finish==2));
                CHECK(menu_page==(finish==4 ? 0 : 1));
            }
    puts("PASS: first confirmation, slot changes, wrap and both exits");
}
"""


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default='cc')
    cc = parser.parse_args().cc
    with tempfile.TemporaryDirectory() as folder:
        src = Path(folder) / 'menu.c'
        exe = src.with_suffix('.exe')
        src.write_text(fixture(), encoding='utf-8')
        if Path(cc).stem.lower() == 'cl':
            flags = ['/std:c11', '/utf-8', str(src), '/Fe:' + str(exe)]
        else:
            flags = ['-std=c11', str(src), '-o', str(exe)]
        subprocess.run([cc, *flags], check=True, cwd=folder)
        subprocess.run([exe], check=True, cwd=folder, timeout=5)
