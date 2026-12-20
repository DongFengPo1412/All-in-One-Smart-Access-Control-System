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
    Enrollment e1 = {0};
    enrollment_key(&e1, 0);
    if (e1.confirmed || e1.slot != 0) return 11;
    enrollment_key(&e1, 2);
    enrollment_key(&e1, 0);
    if (!e1.confirmed) return 12;
    enrollment_key(&e1, 1);
    if (e1.confirmed || e1.slot != 1) return 13;
    for (int i = 0; i < 3; ++i) enrollment_key(&e1, 1);
    if (e1.slot != 0 || e1.confirmed) return 14;
    for (int key = 3; key <= 4; ++key) {
        enrollment_key(&e1, 1);
        enrollment_key(&e1, 2);
        enrollment_key(&e1, key);
        if (e1.confirmed || e1.slot != 0) return 15;
    }
    if (__builtin_strcmp(store_status(0), "   success")) return 16;
    if (__builtin_strcmp(store_status(0xff), "Check slot: ACK?")) return 17;
    if (__builtin_strcmp(store_status(0x18), "  Store failed")) return 18;
    return 0;
}
