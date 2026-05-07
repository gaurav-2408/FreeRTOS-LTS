#include "task.h"
#include "actual.h"
#include "parameters.h"
#include <string.h>

int main(int argc, char *argv[]) {

    if (argc < 2) {
        fprintf(stderr, "Usage: %s <input-file>\n", argv[0]);
        return 1;
    }

    FILE *fp = fopen(argv[1], "r");

    if (fp == NULL) {
        fprintf(stderr, "Unable to open input file: %s\n", argv[1]);
        return 1;
    }

    getdata(fp);
    fclose(fp);

    load_actual("actual.txt");

    int hp = compute_hyperperiod();

    // EDF Scheduler
    edf_scheduler(hp);
    printParameters("EDF", hp, 1);

    // Reset for RM
    log_count = 0;
    voluntary_cs = 0;
    involuntary_cs = 0;
    preemptions_count = 0;
    memset(job_stats, 0, sizeof(job_stats));
    memset(job_count_task, 0, sizeof(job_count_task));
    for(int i = 0; i < task_count; i++) {
        task_set[i].next_release = task_set[i].phase;
    }

    // RM Scheduler
    rm_scheduler(hp);
    printParameters("RM", hp, 0);

    return 0;
}
