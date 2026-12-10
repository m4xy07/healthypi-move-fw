/* SPDX-License-Identifier: MIT */
#ifndef HPI_WATCH_FACES_H
#define HPI_WATCH_FACES_H

/* Stable GATT IDs and persisted values. Append new faces at the end. */
enum hpi_watch_face {
    HPI_FACE_DIGITAL,
    HPI_FACE_MINIMAL,
    HPI_FACE_ORBIT,
    HPI_FACE_SPLIT,
    HPI_FACE_PULSE,
    HPI_FACE_STRIDE,
    HPI_FACE_VITALS,
    HPI_FACE_MERIDIAN,
    HPI_FACE_COUNT,
};

const char *hpi_face_name(int face);
int hpi_v2_face_get(void);
int hpi_v2_face_set(int face);

#endif
