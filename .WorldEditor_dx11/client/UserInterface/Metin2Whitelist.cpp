#include "StdAfx.h"
#include "Metin2Whitelist.h"

// ======
//  Metin2Whitelist.cpp
//  HTTP GET la wl.php via libcurl (deja disponibil in proiect).
//  Serverul adauga IP-ul clientului in tabela PF <game_allowed>.
// ======

#define CURL_STATICLIB
#include <curl/curl.h>
#include <string>
#include <process.h>    // _beginthreadex

// ---- URL endpoint -----------------------------------------------------------
// Port 8303 = "knock port" public (doar wl.php, strict rate limited)
// Port 8302 = panel admin (blocat pana dupa whitelist)
#define M2WL_URL    "http://188.212.103.135:8303/wl"  // oficial - knock port public

// ---- Timeout in secunde -----------------------------------------------------
#define M2WL_CONNECT_TIMEOUT_SEC 5L
#define M2WL_TOTAL_TIMEOUT_SEC   8L

// ---- Callback curl (discard raspuns) ----------------------------------------
static size_t Metin2WL_WriteDiscard(void* /*contents*/, size_t size, size_t nmemb, void* /*userp*/)
{
    return size * nmemb;  // consume fara a salva
}

// ---- Thread worker ----------------------------------------------------------
static unsigned int __stdcall Metin2_RegisterIPThread(void* /*pParam*/)
{
    CURL* curl = curl_easy_init();
    if (!curl)
        return 0;

    curl_easy_setopt(curl, CURLOPT_URL,             M2WL_URL);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION,   Metin2WL_WriteDiscard);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT,  M2WL_CONNECT_TIMEOUT_SEC);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT,         M2WL_TOTAL_TIMEOUT_SEC);
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL,        1L);     // safe in multi-thread
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION,  1L);

    curl_easy_perform(curl);   // eroare ignorata intentionat - fire & forget
    curl_easy_cleanup(curl);

    return 0;
}

// ---- Functia publica --------------------------------------------------------
// Porneste thread-ul de fundal si revine imediat (non-blocking).
// Jocul porneste indiferent daca request-ul reuseste sau nu.
void Metin2_RegisterIP()
{
    unsigned int uThreadID = 0;
    HANDLE hThread = reinterpret_cast<HANDLE>(
        _beginthreadex(NULL, 0, Metin2_RegisterIPThread, NULL, 0, &uThreadID)
    );
    if (hThread)
    {
        ::SetThreadPriority(hThread, THREAD_PRIORITY_BELOW_NORMAL);
        ::CloseHandle(hThread); // detach - fire & forget
    }
}
