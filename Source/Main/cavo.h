// cavo.h - un cavo audio in memoria: chi suona scrive, chi registra legge.
//
// Non dipende dal kernel, cosi' si puo' provare in un programma normale
// (prove/prova_cavo.cpp). Chi chiama deve impedire accessi contemporanei.
//
// Uscita e ingresso del cavo seguono lo stesso orologio (quello del PC), quindi non
// serve ricampionare: i campioni escono identici a come sono entrati. Il lettore resta
// indietro di CAVO_MARGINE per assorbire i ritardi dei timer.
#pragma once

#define CAVO_BYTE       131072u     // potenza di due: 341 ms a 48 kHz, 32 bit, stereo
#define CAVO_MARGINE    5760u       // 15 ms

typedef struct _CAVO
{
    unsigned long long scritti;     // byte entrati da quando il driver e' partito
    unsigned long long letti;       // posizione di chi legge, sullo stesso conto
    int                pronto;      // il lettore ha la sua scorta
    unsigned char      dati[CAVO_BYTE];
} CAVO;

static __inline void CavoCopiaDentro(CAVO* c, const unsigned char* x, unsigned int n)
{
    // Se arriva piu' di quanto ci sta, conta solo la parte finale.
    if (n > CAVO_BYTE)
    {
        c->scritti += n - CAVO_BYTE;
        if (x) { x += n - CAVO_BYTE; }
        n = CAVO_BYTE;
    }
    while (n > 0)
    {
        unsigned int p = (unsigned int)(c->scritti & (CAVO_BYTE - 1));
        unsigned int k = CAVO_BYTE - p < n ? CAVO_BYTE - p : n;
        if (x)
        {
            memcpy(c->dati + p, x, k);
            x += k;
        }
        else
        {
            memset(c->dati + p, 0, k);
        }
        c->scritti += k;
        n -= k;
    }
}

static __inline void CavoCopiaFuori(CAVO* c, unsigned char* y, unsigned int n)
{
    unsigned long long pieni = c->scritti - c->letti;

    // Prima lettura, oppure lettore rimasto troppo indietro: si riparte vicino a chi scrive.
    if (!c->pronto || pieni > CAVO_BYTE / 2)
    {
        if (pieni < (unsigned long long)n + CAVO_MARGINE || n + CAVO_MARGINE > CAVO_BYTE)
        {
            memset(y, 0, n);
            return;
        }
        c->letti = c->scritti - n - CAVO_MARGINE;
        c->pronto = 1;
        pieni = (unsigned long long)n + CAVO_MARGINE;
    }

    unsigned int buoni = pieni < n ? (unsigned int)pieni : n;
    if (buoni < n)
    {
        memset(y + buoni, 0, n - buoni);    // chi suona si e' fermato
        c->pronto = 0;
    }
    while (buoni > 0)
    {
        unsigned int p = (unsigned int)(c->letti & (CAVO_BYTE - 1));
        unsigned int k = CAVO_BYTE - p < buoni ? CAVO_BYTE - p : buoni;
        memcpy(y, c->dati + p, k);
        y += k;
        c->letti += k;
        buoni -= k;
    }
}

// Un'app comincia a registrare: non deve sentire quello che e' passato prima.
static __inline void CavoNuovoLettore(CAVO* c)
{
    c->letti = c->scritti;
    c->pronto = 0;
}
