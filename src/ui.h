#ifndef UI_H
#define UI_H

#include "models.h"
#include <stdbool.h>

void handle_register(void);
User *handle_login(void);

void menu_lecturer(User *user);
void menu_student(User *user);

void handle_add_slot(User *lecturer);
void handle_update_slot(User *lecturer);

bool handle_view_available_slots(void);
void handle_book_slot(User *student);
void handle_cancel_booking(User *student);

void handle_view_weekly_schedule(User *student);
void handle_view_daily_schedule(User *lecturer);

void handle_add_minutes(User *lecturer);
void handle_view_student_history(User *lecturer);

#endif