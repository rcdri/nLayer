/* nLayer probe. Copyright (C) 2026 rcdri. Mozilla Public License 2.0, see include/layer.h.
 *
 * Looks where things are in a TI-OS that nLayer does not know yet, and writes that into a text file. It changes nothing in TI-OS. The
 * file has addresses, how sure they are, what is at some of them now, and the calculator's kind and hardware: nothing of the user's. */
#include <os.h>
#include <libndls.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <syscall-list.h>

typedef struct { uint32_t there; const char *who; unsigned first, n; int load; } Pattern;
#include "patterns.inc"
#define NPAT (sizeof patterns / sizeof *patterns)
#define R32(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define FROM 0x10000000u
#define TO   0x10d00000u                    /* TI-OS's code ends below this in every version */

static const uint32_t *const os = (const uint32_t *)FROM;
static unsigned hits[NPAT];
static uint32_t hit[NPAT][3];
static int score[NPAT];                     /* without a hit: the best place, and how many words are right there */

static bool fits(const Pattern *p, uint32_t i)
{
    for (unsigned k = 0; k < p->n; ++k) if ((os[i + k] & words[p->first + k][0]) != words[p->first + k][1]) return false;
    return true;
}

/* One pass for all: each pattern has a word that has to be there as it is, and those are in a table */
static unsigned key(uint32_t w) { return (w * 2654435761u) >> 20; }
static void search(void)
{
    static int16_t head[4096], next[NPAT];
    static unsigned anchor[NPAT];
    memset(head, -1, sizeof head);
    for (unsigned p = 0; p < NPAT; ++p) {
        unsigned best = 0, rare = 0;
        for (unsigned k = 0; k < patterns[p].n; ++k) {       /* the one with the most different bits: least common */
            const uint32_t *w = words[patterns[p].first + k];
            unsigned bits = w[0] == 0xffffffffu ? 1u + (unsigned)__builtin_popcount(w[1] ^ 0xe1a00000u) : 0;
            if (bits > rare) { rare = bits; best = k; }
        }
        anchor[p] = best;
        unsigned h = key(words[patterns[p].first + best][1]);
        next[p] = head[h];
        head[h] = (int16_t)p;
    }
    for (uint32_t i = 64; i < (TO - FROM) / 4 - 64; ++i)
        for (int p = head[key(os[i])]; p >= 0; p = next[p]) {
            uint32_t at = i - anchor[p];
            if (!fits(&patterns[p], at)) continue;
            if (hits[p] < 3) hit[p][hits[p]] = at;
            ++hits[p];
        }
    for (unsigned p = 0; p < NPAT; ++p) {                     /* those that look different here: what is most like them */
        if (hits[p]) continue;
        const Pattern *q = &patterns[p];
        for (uint32_t i = 64; i < (TO - FROM) / 4 - 64; ++i) {
            int right = 0;
            for (unsigned k = 0; k < q->n; ++k) {
                right += (os[i + k] & words[q->first + k][0]) == words[q->first + k][1];
                if (right + (int)(q->n - k - 1) <= score[p]) break;
            }
            if (right > score[p]) { score[p] = right; hit[p][0] = i; }
        }
    }
}

/* what a pattern is about: the place itself, or the address that one of its instructions loads */
static uint32_t result(const Pattern *q, uint32_t i)
{
    if (q->load < 0) return FROM + 4 * i;
    uint32_t at = FROM + 4 * (i + (unsigned)q->load), w = R32(at), imm = w & 0xfffu;
    if ((w & 0x0f7f0000u) != 0x051f0000u) return 0;
    at = w & 0x00800000u ? at + 8 + imm : at + 8 - imm;
    return at & 3u ? 0 : R32(at);
}
static bool data(uint32_t a) { return a >= 0x10c00000u && a < 0x13fff000u && !(a & 3u); }

static void dump(FILE *f, uint32_t a, unsigned n)
{
    for (unsigned k = 0; k < n; ++k) fprintf(f, " %08lx", (unsigned long)R32(a + 4 * k));
}

#define ADDR(name) ({ register uint32_t r0_ __asm__("r0"); \
    __asm__ volatile("swi %1" : "=r"(r0_) : "i"(e_##name | __SYSCALLS_ISVAR) : "r1", "r2", "r3", "r12", "lr", "memory", "cc"); r0_; })
#define CALLS X(malloc) X(free) X(realloc) X(fopen) X(fread) X(fwrite) X(fclose) X(fseek) X(ftell) X(remove) X(rename) X(stat) X(mkdir) X(rmdir) \
    X(opendir) X(readdir) X(closedir) X(TCC_Current_Task_Pointer) X(TCC_Terminate_Task) X(TCT_Local_Control_Interrupts) X(get_event) \
    X(send_key_event) X(send_click_event) X(send_pad_event) X(refresh_homescr) X(refresh_docbrowser) X(touchpad_read)

/* what is there now, in all the data that was found: twice, with the dialog and some time in between */
static uint32_t now[2][NPAT][12];
static uint32_t picture[2][8], pointer[2][8], touch[2][8], task[12];
static uint32_t about(uint32_t there)
{
    for (unsigned p = 0; p < NPAT; ++p)
        if (patterns[p].there == there && patterns[p].load >= 0 && (hits[p] || score[p])) {
            uint32_t a = result(&patterns[p], hit[p][0]);
            return data(a) ? a : 0;
        }
    return 0;
}
static void keep(uint32_t *to, uint32_t a) { if (data(a)) for (unsigned k = 0; k < 8; ++k) to[k] = R32(a + 4 * k); }
static void look(int which)
{
    uint32_t a1 = about(0x113c3868u), a2 = about(0x1144dcb8u);
    if (a1 && data(a1 + 0x180)) keep(pointer[which], R32(a1 + 0x180));      /* what TI-OS knows of its pointer, and of the pad */
    if (a2) keep(touch[which], a2 + 0x520);
    for (unsigned p = 0; p < NPAT; ++p) {
        uint32_t a = hits[p] || score[p] ? result(&patterns[p], hit[p][0]) : 0;
        if (patterns[p].load < 0 || !data(a)) continue;
        for (unsigned k = 0; k < 12; ++k) now[which][p][k] = R32(a + 4 * k);
        if (patterns[p].there == 0x113c1b44u && data(R32(a)))          /* the display: what it points to */
            for (unsigned k = 0; k < 8; ++k) picture[which][k] = R32(R32(a) + 4 * k);
    }
}

int main(void)
{
    static const char *const path = "/documents/nlayer-report.tns";
    if (!is_cx2) {
        show_msgbox("nLayer probe", "This is for the TI-Nspire CX II.");
        return 0;
    }
    search();
    look(0);
    show_msgbox("nLayer probe", "This only looks where things are in TI-OS and saves a small text file. It changes nothing.\n\n"
                                "Please move the pointer a little now, then choose OK.");
    look(1);

    FILE *f = fopen(path, "wb");
    if (!f) { show_msgbox("nLayer probe", "The report could not be saved. Is there room in My Documents?"); return 1; }
    fprintf(f, "nLayer probe 1\nkind %08lx, Ndless r%u, hwtype %u, hwsubtype %u\n", (unsigned long)R32(0x10000020), nl_ndless_rev(), nl_hwtype(), nl_hwsubtype());
    fputs("head", f); dump(f, FROM, 16);
    fputs("\nsums", f);
    for (uint32_t a = FROM; a < TO; a += 0x100000u) {
        uint32_t s = 2166136261u;
        for (uint32_t b = a; b < a + 0x100000u; b += 4) s = (s ^ R32(b)) * 16777619u;
        fprintf(f, " %08lx", (unsigned long)s);
    }
    fputs("\nlcd", f); dump(f, 0xC0000000u, 12); fputs(" /", f); dump(f, 0xC0000C00u, 6);
    fputs("\ncalls\n", f);
#define X(n) { uint32_t a = ADDR(n); fprintf(f, " " #n " %08lx", (unsigned long)a); if (a >= FROM && a < 0x13fff000u && !(a & 3u)) dump(f, a, 2); fputc('\n', f); }
    CALLS
    uint32_t ge = ADDR(get_event);
    fputs("get_event", f); if (ge >= FROM && ge < TO) dump(f, ge, 32);
    uint32_t me = (uint32_t)(uintptr_t)TCC_Current_Task_Pointer();            /* TI-OS's GUI task: its name and priority */
    fputs("\ntask", f); if (me >= FROM && me < 0x13fff000u && !(me & 3u)) { for (unsigned k = 0; k < 12; ++k) task[k] = R32(me + 4 * k); for (unsigned k = 0; k < 12; ++k) fprintf(f, " %08lx", (unsigned long)task[k]); }
    fputs("\npatterns: there, hits or how much is right, here\n", f);
    unsigned found = 0;
    for (unsigned p = 0; p < NPAT; ++p) {
        const Pattern *q = &patterns[p];
        fprintf(f, " %08lx %s ", (unsigned long)q->there, q->who);
        if (hits[p]) fprintf(f, "x%u", hits[p]); else fprintf(f, "%d/%u", score[p], q->n);
        if (hits[p] == 1) ++found;
        for (unsigned h = 0; h < (hits[p] > 3 ? 3 : hits[p] ? hits[p] : 1); ++h) fprintf(f, " %08lx", (unsigned long)result(q, hit[p][h]));
        fputs(" :", f);
        dump(f, FROM + 4 * hit[p][0], hits[p] ? 2 : q->n);
        fputc('\n', f);
    }
    for (int t = 0; t < 2; ++t) {
        fprintf(f, "now %d\n display", t);
        for (unsigned k = 0; k < 8; ++k) fprintf(f, " %08lx", (unsigned long)picture[t][k]);
        fputs("\n pointer", f);
        for (unsigned k = 0; k < 8; ++k) fprintf(f, " %lx", (unsigned long)pointer[t][k]);
        fputs("\n touch", f);
        for (unsigned k = 0; k < 8; ++k) fprintf(f, " %lx", (unsigned long)touch[t][k]);
        fputc('\n', f);
        for (unsigned p = 0; p < NPAT; ++p) {
            if (patterns[p].load < 0) continue;
            fprintf(f, " %08lx", (unsigned long)patterns[p].there);
            for (unsigned k = 0; k < 12; ++k) fprintf(f, " %lx", (unsigned long)now[t][p][k]);
            fputc('\n', f);
        }
    }
    fputs("end\n", f);
    bool ok = !ferror(f);
    ok = !fclose(f) && ok;
    refresh_osscr();
    char text[200];
    if (ok) snprintf(text, sizeof text, "Done: %u of %u found.\n\nPlease send back the file \"nlayer-report\". It is in My Documents.", found, (unsigned)NPAT);
    else snprintf(text, sizeof text, "The report could not be saved. Is there room on the calculator?");
    show_msgbox("nLayer probe", text);
    return 0;
}
