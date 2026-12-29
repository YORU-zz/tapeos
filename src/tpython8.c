/* tpython8.c - Tiny Python file-object
 * methods (B37), split from tpython7.c for
 * CC's per-file relocation cap.  State lives
 * in tpython7.c; see there for the model. */
#include "tpython.h"
int pyf_closed(int idx)
{
    return idx < 0 || idx >= PYFILE_MAX ||
           pyf_mode[idx] == 0;
}
int pyf_tell(int idx)
{
    return pyf_closed(idx) ? -1 : pyf_pos[idx];
}
int pyf_seek(int idx, int pos)
{
    if (pyf_closed(idx))
        return -1;
    if (pos < 0)
        pos = 0;
    if (pos > pyf_len[idx])
        pos = pyf_len[idx];
    pyf_pos[idx] = pos;
    return pos;
}
int pyf_read(int idx, char *buf, int cap,
             int count)
{
    int n;
    int i;
    if (pyf_closed(idx) ||
        pyf_mode[idx] == 2)
        return -1;
    n = pyf_len[idx] - pyf_pos[idx];
    if (count >= 0 && n > count)
        n = count;
    if (n > cap - 1)
        n = cap - 1;
    for (i = 0; i < n; i++)
        buf[i] = pyf_buf[idx][pyf_pos[idx] + i];
    buf[n] = 0;
    pyf_pos[idx] += n;
    return n;
}
int pyf_readline(int idx, char *buf, int cap)
{
    int i;
    if (pyf_closed(idx) ||
        pyf_mode[idx] == 2)
        return -1;
    i = 0;
    while (pyf_pos[idx] < pyf_len[idx]) {
        char c;
        c = pyf_buf[idx][pyf_pos[idx]];
        pyf_pos[idx]++;
        if (i < cap - 1) {
            buf[i] = c;
            i++;
        }
        if (c == '\n')
            break;
    }
    buf[i] = 0;
    return i;
}
int pyf_write(int idx, char *data)
{
    int i;
    int n;
    if (pyf_closed(idx) ||
        pyf_mode[idx] == 1)
        return -1;
    n = s_len(data);
    for (i = 0; i < n; i++) {
        if (pyf_pos[idx] >= PYFILE_CAP - 1)
            return -1;
        pyf_buf[idx][pyf_pos[idx]] = data[i];
        pyf_pos[idx]++;
        if (pyf_pos[idx] > pyf_len[idx])
            pyf_len[idx] = pyf_pos[idx];
    }
    pyf_buf[idx][pyf_len[idx]] = 0;
    return n;
}
int pyf_close(int idx)
{
    int r;
    r = 0;
    if (pyf_closed(idx))
        return 0;
    if (pyf_mode[idx] == 2 ||
        pyf_mode[idx] == 3)
        r = pyf_flush(idx);
    pyf_mode[idx] = 0;
    pyf_len[idx] = 0;
    pyf_pos[idx] = 0;
    return r;
}
