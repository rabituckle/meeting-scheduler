#include <stdio.h>

#include "src/models.h"
#include "src/ui.h"
#include "src/services.h"

int main(void) {
    int choice;
    User *current_user = NULL;

    if (services_init() != ERR_SUCCESS) {
        fprintf(stderr, "Không thể khởi tạo hệ thống.\n");
        return 1;
    }

    while (1) {
        if (current_user == NULL) {
            printf("\n========== MEETING SCHEDULER ==========\n");
            printf("[1] Đăng ký\n");
            printf("[2] Đăng nhập\n");
            printf("[0] Thoát\n");

            printf("Chọn chức năng: ");

            if (scanf("%d", &choice) != 1) {
                int ch;
                while ((ch = getchar()) != '\n' && ch != EOF) {}
                printf("-> Vui lòng nhập số hợp lệ.\n");
                continue;
            }

            /* Loại bỏ newline còn lại sau scanf */
            int ch;
            while ((ch = getchar()) != '\n' && ch != EOF) {}

            switch (choice) {
                case 1:
                    handle_register();
                    break;

                case 2:
                    current_user = handle_login();
                    break;

                case 0:
                    services_shutdown();
                    printf("Đã thoát chương trình.\n");
                    return 0;

                default:
                    printf("-> Chức năng không hợp lệ.\n");
            }
        } else {
            if (current_user->role == ROLE_TEACHER) {
                menu_lecturer(current_user);
            } else {
                menu_student(current_user);
            }

            current_user = NULL;
            printf("-> Đã đăng xuất!\n");
        }
    }
}