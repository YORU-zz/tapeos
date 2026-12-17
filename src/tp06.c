#include "tperl.h"
void rx_compile_alt(void)
{
    int split_pc = -1;
    int jmp_pc[16];
    int njmp = 0;
    for (;;) {
        int branch_start;
        if (split_pc >= 0) {
            /* previous branch needs JMP to end;
             * handled below */
        }
        branch_start = rx_n;
        while (*rx_pat && *rx_pat != '|' &&
               *rx_pat != ')')
            rx_piece();
        if (*rx_pat == '|') {
            int sp, i;
            rx_pat++;
            /* insert SPLIT at branch_start,
             * JMP after branch */
            for (i = rx_n; i > branch_start; i--)
                rx_code[i] = rx_code[i-1];
            rx_n++;
            /* fix targets in shifted region */
            for (i = branch_start + 1; i < rx_n; i++) {
                if (rx_code[i].op == 8 ||
                    rx_code[i].op == 9) {
                    if (rx_code[i].a >= branch_start)
                        rx_code[i].a++;
                    if (rx_code[i].op == 8 &&
                        rx_code[i].b >= branch_start)
                        rx_code[i].b++;
                }
            }
            sp = branch_start;
            rx_code[sp].op = 8;
            rx_code[sp].a = branch_start + 1;
            rx_code[sp].b = rx_n + 1; /* next branch */
            if (njmp < 16)
                jmp_pc[njmp++] = rx_emit(9, 0, 0);
            else rx_emit(9, 0, 0);
            split_pc = sp;
            continue;
        }
        break;
    }
    {
        int i;
        for (i = 0; i < njmp; i++)
            rx_code[jmp_pc[i]].a = rx_n;
    }
}

int rx_vm(int pc, int pos)
{
    for (;;) {
        RInst *in;
        if (++regex_steps > 200000) return 0;
        in = &rx_code[pc];
        switch (in->op) {
        case 1:
            if (pos < rx_len &&
                (in->b ?
                 tolower_((unsigned char)rx_str[pos])
                 == tolower_(in->a) :
                 (unsigned char)rx_str[pos] == in->a)) {
                pos++; pc++;
                continue;
            }
            return 0;
        case 2:
            if (pos < rx_len &&
                (in->a || rx_str[pos] != '\n')) {
                pos++; pc++;
                continue;
            }
            return 0;
        case 3:
            if (pos < rx_len &&
                class_test(in->a,
                    (unsigned char)rx_str[pos])) {
                pos++; pc++;
                continue;
            }
            return 0;
        case 4:
            if (pos == 0 ||
                rx_str[pos-1] == '\n') {
                pc++;
                continue;
            }
            return 0;
        case 5:
            if (pos == rx_len ||
                (pos == rx_len - 1 &&
                 rx_str[pos] == '\n') ||
                rx_str[pos] == '\n') {
                pc++;
                continue;
            }
            return 0;
        case 6: {
            int before = pos > 0 &&
                isalnum_((unsigned char)rx_str[pos-1]);
            int after = pos < rx_len &&
                isalnum_((unsigned char)rx_str[pos]);
            int wb = before != after;
            if (in->a) wb = !wb;
            if (wb) { pc++; continue; }
            return 0;
        }
        case 12: { /* lookahead a=negate b=end */
            int save_slots[20];
            int i2, r;
            for (i2 = 0; i2 < 20; i2++)
                save_slots[i2] = rx_slots[i2];
            r = rx_vm(pc + 1, pos);
            for (i2 = 0; i2 < 20; i2++)
                rx_slots[i2] = save_slots[i2];
            if (r != in->a) { pc = in->b; continue; }
            return 0;
        }
        case 7: {
            int old = rx_slots[in->a];
            rx_slots[in->a] = pos;
            if (rx_vm(pc + 1, pos)) return 1;
            rx_slots[in->a] = old;
            return 0;
        }
        case 8:
            if (rx_vm(in->a, pos)) return 1;
            pc = in->b;
            continue;
        case 9:
            pc = in->a;
            continue;
        case 10:
            rx_slots[1] = pos;
            return 1;
        case 11: {
            int s = rx_slots[in->a * 2];
            int e = rx_slots[in->a * 2 + 1];
            int i, n;
            if (s < 0 || e < s) return 0;
            n = e - s;
            if (pos + n > rx_len) return 0;
            for (i = 0; i < n; i++) {
                int a = (unsigned char)rx_str[pos+i];
                int b = (unsigned char)rx_str[s+i];
                if (rx_icase) {
                    a = tolower_(a); b = tolower_(b);
                }
                if (a != b) return 0;
            }
            pos += n;
            pc++;
            continue;
        }
        default:
            return 0;
        }
    }
}

int regex_match(char *pat, char *str,
                       int len, int from, int icase)
{
    int i, pos;
    rx_n = 0;
    rx_nclass = 0;
    rx_groups = 0;
    rx_icase = icase;
    rx_dotall = 0;
    rx_pat = pat;
    rx_emit(7, 0, 0);
    rx_compile_alt();
    rx_emit(10, 0, 0);
    if (flow) return 0;
    rx_str = str;
    rx_len = len;
    for (pos = from; pos <= len; pos++) {
        for (i = 0; i < 20; i++) rx_slots[i] = -1;
        regex_steps = 0;
        if (rx_vm(0, pos)) {
            cap_base = str;
            cap_len = len;
            cap_n = rx_groups;
            for (i = 0; i < 10; i++) {
                cap_s[i] = rx_slots[i * 2];
                cap_e[i] = rx_slots[i * 2 + 1];
            }
            return 1;
        }
        if (flow) return 0;
    }
    return 0;
}

void lv_clear(void)
{
    lv_kind = LV_NONE;
    lv_sym = 0; lv_arr = 0; lv_hash = 0;
    lv_key = 0; lv_ref = 0; lv_nlist = 0;
}

Val *lv_get(void)
{
    switch (lv_kind) {
    case LV_SCALAR: return vinc(lv_sym->sv);
    case LV_ELEM: return vinc(arr_get(lv_arr, lv_idx));
    case LV_HELEM: return vinc(hash_get(lv_hash, lv_key));
    case LV_DEREF:
        return vinc((Val *)(long)lv_ref->num);
    default: return 0;
    }
}

