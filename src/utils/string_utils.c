#include "string_utils.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int parse_month(const char *month) {
    const char *months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

    for (int i = 0; i < 12; i++) {
        if (strcmp(month, months[i]) == 0)
            return i;
    }

    return -1;
}

time_t parse_time(const char *s) {
    struct tm tm = {0};
    char month[4];
    int d, h, m;

    time_t n = time(NULL);
    if (n == (time_t)-1)
        return (time_t)-1;

    tm.tm_year = localtime(&n)->tm_year;

    // MM dd HH:mm (mois jour heure:minutes)
    if (sscanf(s, "%3s %d %d:%d", month, &d, &h, &m) != 4) {
        perror("Error while parsing time given !");
        return (time_t)-1;
    }

    int month_num = parse_month(month);
    if (month_num == -1) {
        perror("Error while parsing time given !");
        return (time_t)-1;
    }

    tm.tm_hour = h;
    tm.tm_mon = month_num;
    tm.tm_min = m;
    tm.tm_mday = d;
    tm.tm_sec = 0;

    time_t res = mktime(&tm);
    if (res == (time_t) -1) {
        perror("Error while recreating time");
    }
    return res;
}