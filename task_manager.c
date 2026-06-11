/*
 * task_manager.c — CLI Task Manager (To-Do List)
 *
 * Features:
 *   - Add tasks with priority (High / Medium / Low)
 *   - Mark tasks as done
 *   - Filter by status or priority
 *   - Due date support (dd-mm-yyyy)
 *   - Persistent storage via binary file
 *   - Undo last delete
 *
 * Compile: gcc -o task_manager task_manager.c
 * Run:     ./task_manager
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_TASKS   200
#define DESC_LEN    128
#define DATE_LEN    12
#define DATA_FILE   "tasks.dat"

/* ── types ───────────────────────────────────────────────── */

typedef enum { LOW = 0, MEDIUM = 1, HIGH = 2 } Priority;
typedef enum { PENDING = 0, DONE = 1 } Status;

typedef struct {
    int      id;
    char     desc[DESC_LEN];
    Priority priority;
    Status   status;
    char     due[DATE_LEN];   /* "dd-mm-yyyy" or "none" */
} Task;

static Task tasks[MAX_TASKS];
static int  count    = 0;
static int  next_id  = 1;
static Task undo_buf;           /* stores last deleted task */
static int  can_undo = 0;

/* ── helpers ─────────────────────────────────────────────── */

static const char *prio_str(Priority p) {
    switch (p) {
        case HIGH:   return "\033[1;31mHIGH  \033[0m";
        case MEDIUM: return "\033[1;33mMEDIUM\033[0m";
        default:     return "\033[1;32mLOW   \033[0m";
    }
}

static const char *status_str(Status s) {
    return s == DONE ? "\033[32m[DONE]   \033[0m"
                     : "\033[33m[PENDING]\033[0m";
}

/* ── file I/O (binary) ───────────────────────────────────── */

static void save(void) {
    FILE *f = fopen(DATA_FILE, "wb");
    if (!f) { perror("fopen"); return; }
    fwrite(&count,   sizeof(int), 1, f);
    fwrite(&next_id, sizeof(int), 1, f);
    fwrite(tasks, sizeof(Task), count, f);
    fclose(f);
}

static void load(void) {
    FILE *f = fopen(DATA_FILE, "rb");
    if (!f) return;
    fread(&count,   sizeof(int), 1, f);
    fread(&next_id, sizeof(int), 1, f);
    fread(tasks, sizeof(Task), count, f);
    fclose(f);
    printf("Loaded %d tasks.\n", count);
}

/* ── CRUD ────────────────────────────────────────────────── */

static void add_task(void) {
    if (count >= MAX_TASKS) { printf("Task list full.\n"); return; }

    Task *t = &tasks[count];
    t->id     = next_id++;
    t->status = PENDING;

    printf("Description: ");
    scanf(" %127[^\n]", t->desc);

    printf("Priority (0=Low, 1=Medium, 2=High): ");
    int p; scanf("%d", &p);
    t->priority = (p < 0 || p > 2) ? LOW : (Priority)p;

    printf("Due date (dd-mm-yyyy) or 'none': ");
    scanf("%11s", t->due);

    count++;
    save();
    printf("Task #%d added.\n", t->id);
}

static void print_task(const Task *t) {
    printf("  #%-3d %s %s  Due:%-12s  %s\n",
           t->id, status_str(t->status), prio_str(t->priority),
           t->due, t->desc);
}

static void view_tasks(int filter_status, int filter_prio) {
    /* filter_status: -1=all, 0=pending, 1=done  */
    /* filter_prio:   -1=all, 0=low, 1=med, 2=high */
    int shown = 0;
    for (int i = 0; i < count; i++) {
        if (filter_status != -1 && tasks[i].status   != filter_status) continue;
        if (filter_prio   != -1 && tasks[i].priority != filter_prio)   continue;
        print_task(&tasks[i]);
        shown++;
    }
    if (!shown) printf("  (no tasks match filter)\n");
    else        printf("  %d task(s) shown.\n", shown);
}

static void mark_done(void) {
    int id;
    printf("Enter task ID to mark done: ");
    scanf("%d", &id);
    for (int i = 0; i < count; i++) {
        if (tasks[i].id == id) {
            tasks[i].status = DONE;
            save();
            printf("Task #%d marked as done.\n", id);
            return;
        }
    }
    printf("Task #%d not found.\n", id);
}

static void delete_task(void) {
    int id;
    printf("Enter task ID to delete: ");
    scanf("%d", &id);
    for (int i = 0; i < count; i++) {
        if (tasks[i].id == id) {
            undo_buf = tasks[i];
            can_undo = 1;
            printf("Deleted: \"%s\"\n", tasks[i].desc);
            tasks[i] = tasks[--count];
            save();
            return;
        }
    }
    printf("Task #%d not found.\n", id);
}

static void undo_delete(void) {
    if (!can_undo) { printf("Nothing to undo.\n"); return; }
    if (count >= MAX_TASKS) { printf("List full, cannot undo.\n"); return; }
    tasks[count++] = undo_buf;
    can_undo = 0;
    save();
    printf("Restored: \"%s\"\n", undo_buf.desc);
}

/* ── stats ───────────────────────────────────────────────── */

static void show_stats(void) {
    int done = 0, high = 0, med = 0, low = 0;
    for (int i = 0; i < count; i++) {
        if (tasks[i].status == DONE) done++;
        switch (tasks[i].priority) {
            case HIGH:   high++; break;
            case MEDIUM: med++;  break;
            default:     low++;  break;
        }
    }
    printf("\n=== Task Statistics ===\n");
    printf("  Total   : %d\n", count);
    printf("  Done    : %d\n", done);
    printf("  Pending : %d\n", count - done);
    printf("  High    : %d  Medium: %d  Low: %d\n", high, med, low);
    if (count)
        printf("  Completion: %.1f%%\n", (float)done / count * 100);
    printf("=======================\n\n");
}

/* ── sort by priority ────────────────────────────────────── */

static void sort_by_priority(void) {
    for (int i = 0; i < count - 1; i++)
        for (int j = 0; j < count - i - 1; j++)
            if (tasks[j].priority < tasks[j+1].priority) {
                Task tmp   = tasks[j];
                tasks[j]   = tasks[j+1];
                tasks[j+1] = tmp;
            }
    printf("Tasks sorted by priority (High first):\n");
    view_tasks(-1, -1);
}

/* ── menu ────────────────────────────────────────────────── */

int main(void) {
    load();
    int choice;

    while (1) {
        printf("\n===== Task Manager =====\n");
        printf("1. Add task\n");
        printf("2. View all tasks\n");
        printf("3. View pending only\n");
        printf("4. View by priority (High)\n");
        printf("5. Mark task as done\n");
        printf("6. Delete task\n");
        printf("7. Undo last delete\n");
        printf("8. Sort by priority\n");
        printf("9. Statistics\n");
        printf("0. Exit\n");
        printf("Choice: ");
        scanf("%d", &choice);

        switch (choice) {
            case 1: add_task();           break;
            case 2: view_tasks(-1, -1);   break;
            case 3: view_tasks(0,  -1);   break;
            case 4: view_tasks(-1,  2);   break;
            case 5: mark_done();          break;
            case 6: delete_task();        break;
            case 7: undo_delete();        break;
            case 8: sort_by_priority();   break;
            case 9: show_stats();         break;
            case 0: printf("Goodbye!\n"); return 0;
            default: printf("Invalid.\n");
        }
    }
}
