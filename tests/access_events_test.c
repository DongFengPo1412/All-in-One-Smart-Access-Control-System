#include "access_events.h"

int run_tests(void)
{
    FaceEvent e = {0};
    face_notify(&e, 0);
    if (face_take(&e, 1)) return 1;
    face_listen(&e, 1);
    face_notify(&e, 10);
    if (!face_take(&e, 1009)) return 2;
    if (face_take(&e, 1009)) return 3;
    face_notify(&e, 20);
    if (face_take(&e, 1020)) return 4;
    face_notify(&e, 30);
    face_listen(&e, 0);
    face_notify(&e, 31);
    face_listen(&e, 1);
    if (face_take(&e, 32)) return 5;
    face_notify(&e, UINT32_MAX - 20);
    if (!face_take(&e, 25)) return 6;
    face_notify(&e, UINT32_MAX - 20);
    if (face_take(&e, 990)) return 7;
    if (__builtin_strcmp(delete_status(0), "   success")) return 8;
    if (__builtin_strcmp(delete_status(0xff), "  No valid ACK")) return 9;
    if (__builtin_strcmp(delete_status(0x10), "  Delete failed")) return 10;
    return 0;
}
