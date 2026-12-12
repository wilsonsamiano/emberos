/* The window app's work, in the background: getting the image ready
 * (downloading it, or checking a local one), then writing it through the
 * command-line writer started with admin rights (ember-flasher flash
 * --elevated --machine), whose progress it reads.
 * SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef EF_JOB_H
#define EF_JOB_H
#include "../platform.h"
#include <limits.h>
#include <stdint.h>

typedef enum {
    JOB_IDLE, JOB_DOWNLOAD, JOB_CHECK, JOB_AUTH, JOB_WRITE, JOB_SYNC, JOB_VERIFY,
    JOB_DONE, JOB_FAILED, JOB_CANCELLED
} job_stage;

typedef struct {
    job_stage stage;
    uint64_t done, total;  /* this stage's progress, in bytes */
    uint64_t written;      /* bytes on the card */
    double stage_start;    /* seconds (job_now) when this stage began */
    double start;          /* when the job began */
    double end;            /* when it ended */
    char err[512];
    char sha256[65];
    int verified, checked_image;  /* checked_image: 1 matched SHA256SUMS, 0 no sums */
} job_status;

typedef struct {
    char model[64];        /* download the newest image for this device, or */
    char tag[128];         /* (from this release; "" newest) */
    char image[PATH_MAX];  /* write this file */
    ef_drive drive;
    unsigned flags;        /* EF_ALLOW_LOOP for testing */
    int verify;
} job_req;

double job_now(void);
void job_start(const job_req *r);
void job_get(job_status *s);
void job_cancel(void);
/* 1 while the background work runs */
int job_busy(void);
/* after DONE / FAILED / CANCELLED: back to IDLE */
void job_reset(void);

/* the list of devices, fetched in the background when the app starts */
#include "../fetch.h"
typedef struct { int state; /* 0 loading, 1 ready, -1 failed */ int n; fetch_model m[64]; char err[256]; } job_models;
void job_models_fetch(void);
void job_models_get(job_models *out);

#endif
