// cavi.h - i due cavi del driver. Funzioni chiamabili fino a DISPATCH_LEVEL.
#ifndef _AUDIOLOOPBACK_CAVI_H_
#define _AUDIOLOOPBACK_CAVI_H_

#define NUMERO_CAVI 2

VOID CaviInizia();
VOID CavoScrivi(_In_ ULONG Indice, _In_reads_bytes_opt_(Byte) const BYTE* Dati, _In_ ULONG Byte);   // NULL = silenzio
VOID CavoLeggi(_In_ ULONG Indice, _Out_writes_bytes_(Byte) BYTE* Dati, _In_ ULONG Byte);
VOID CavoAzzeraLettore(_In_ ULONG Indice);

#endif
