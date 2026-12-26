// cavi.cpp - i due cavi del driver, ognuno con il suo lucchetto.
#include "definitions.h"
#include "cavi.h"
#include "cavo.h"

// Memoria non paginabile: ci si arriva anche a DISPATCH_LEVEL.
#pragma code_seg()

static CAVO       g_Cavi[NUMERO_CAVI];
static KSPIN_LOCK g_Lucchetti[NUMERO_CAVI];

VOID CaviInizia()
{
    RtlZeroMemory(g_Cavi, sizeof(g_Cavi));
    for (ULONG i = 0; i < NUMERO_CAVI; i++)
    {
        KeInitializeSpinLock(&g_Lucchetti[i]);
    }
}

VOID CavoScrivi(_In_ ULONG Indice, _In_reads_bytes_opt_(Byte) const BYTE* Dati, _In_ ULONG Byte)
{
    KIRQL irql;
    if (Indice >= NUMERO_CAVI)
    {
        return;
    }
    KeAcquireSpinLock(&g_Lucchetti[Indice], &irql);
    CavoCopiaDentro(&g_Cavi[Indice], Dati, Byte);
    KeReleaseSpinLock(&g_Lucchetti[Indice], irql);
}

VOID CavoLeggi(_In_ ULONG Indice, _Out_writes_bytes_(Byte) BYTE* Dati, _In_ ULONG Byte)
{
    KIRQL irql;
    if (Indice >= NUMERO_CAVI)
    {
        RtlZeroMemory(Dati, Byte);
        return;
    }
    KeAcquireSpinLock(&g_Lucchetti[Indice], &irql);
    CavoCopiaFuori(&g_Cavi[Indice], Dati, Byte);
    KeReleaseSpinLock(&g_Lucchetti[Indice], irql);
}

VOID CavoAzzeraLettore(_In_ ULONG Indice)
{
    KIRQL irql;
    if (Indice >= NUMERO_CAVI)
    {
        return;
    }
    KeAcquireSpinLock(&g_Lucchetti[Indice], &irql);
    CavoNuovoLettore(&g_Cavi[Indice]);
    KeReleaseSpinLock(&g_Lucchetti[Indice], irql);
}
