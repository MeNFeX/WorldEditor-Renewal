#pragma once
// ======
//  Metin2Whitelist.h
//  Notifica serverul de anti-DDoS ca IP-ul jucatorului e valid (whitelist PF).
//  Foloseste libcurl (deja linkat in proiect via libcurl_a.lib).
// ======

// Apeleaza HTTP GET la wl.php intr-un thread de fundal (non-blocking).
// IP-ul este adaugat automat in tabela PF <game_allowed> de catre server.
void Metin2_RegisterIP();
