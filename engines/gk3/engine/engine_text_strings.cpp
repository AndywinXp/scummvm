/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "common/scummsys.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/str.h"
#include "common/str-enc.h"
#include "common/textconsole.h"
#include "common/ustr.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vec4.h"
#include "gk3/config/config_file.h"
#include "gk3/host/registry.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/path_file_mgr.h"

namespace Gk3 {

struct ExeString {
	int32 id;
	const char *text;
	int minBuild;
};

static const ExeString kExeStringsEnglish[] = {
	{ 0x3F2, "(Quick Save)", kExeBuildOct1999 },
	{ 0x3F3, "[Empty]", kExeBuildOct1999 },
	{ 0x138C, "Cannot play movie %s, perhaps the game has not been installed correctly.", kExeBuildOct1999 },
	{ 0x1389, "Some resource files haven't been copied to the hard disk (or I can't find them), which prevents Gabriel Knight 3 from running.\n\nPlease run the installer on the disc to play.", kExeBuildOct1999 },
	{ 0x138D, "An error occurred while trying to read from a critical data resource (%s). You may need to reboot your machine.", kExeBuildOct1999 },
	{ 0x13BA, "Write error", kExeBuildOct1999 },
	{ 0x13BB, "Read error", kExeBuildOct1999 },
	{ 0x13BC, "Cannot create save file", kExeBuildOct1999 },
	{ 0x13BD, "File not found", kExeBuildOct1999 },
	{ 0x13BE, "Unrecognized format (not a Gabriel Knight 3 save file)", kExeBuildOct1999 },
	{ 0x13BF, "Corruption detected in save file", kExeBuildOct1999 },
	{ 0x13C0, "Client code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C1, "Core code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C2, "Unknown error", kExeBuildOct1999 },
	{ 0x13CE, "An error occurred while %s the game: '%s'", kExeBuildOct1999 },
	{ 0x13CF, "saving", kExeBuildOct1999 },
	{ 0x13D0, "loading", kExeBuildOct1999 },
	{ 0x13D1, "While %s file '%s', %d warnings were logged. System may be unstable.\n\nWarnings have been logged to the error file.", kExeBuildOct1999 },
	{ 0x5A3E, "Low", kExeBuildOct1999 },
	{ 0x5A3F, "Medium", kExeBuildOct1999 },
	{ 0x5A40, "High", kExeBuildOct1999 },
	{ 0x5A41, "Low", kExeBuildOct1999 },
	{ 0x5A42, "Medium", kExeBuildOct1999 },
	{ 0x5A43, "High", kExeBuildOct1999 }
};

static const ExeString kExeStringsFrench[] = {
	{ 0x3F2, "(Sauvegarde Rapide)", kExeBuildOct1999 },
	{ 0x3F3, "[Vide]", kExeBuildOct1999 },
	{ 0x138C, "Impossible de lancer la s\351quence %s, le jeu n'a peut-\352tre pas \351t\351 install\351 correctement.", kExeBuildOct1999 },
	{ 0x1389, "Certains fichiers ressources n'ont pas \351t\351 copi\351s sur le disque dur (je ne peux pas les trouver), Gabriel Knight 3 ne peut donc pas \352tre lanc\351. \n\nVeuillez lancer l'installation du disque avant de commencer \340 jouer.", kExeBuildOct1999 },
	{ 0x138D, "Une erreur est apparue au moment de la lecture d'une donn\351e ressource critique (%s). Vous devrez sans doute red\351marrer votre ordinateur.", kExeBuildOct1999 },
	{ 0x13BA, "Erreur d'\351criture", kExeBuildOct1999 },
	{ 0x13BB, "Erreur de lecture", kExeBuildOct1999 },
	{ 0x13BC, "Impossible de cr\351er un fichier de sauvegarde", kExeBuildOct1999 },
	{ 0x13BD, "Fichier introuvable", kExeBuildOct1999 },
	{ 0x13BE, "Format inconnu (ce n'est pas un fichier de sauvegarde Gabriel Knight 3)", kExeBuildOct1999 },
	{ 0x13BF, "Erreur d\351tect\351e dans fichier de sauvegarde", kExeBuildOct1999 },
	{ 0x13C0, "Client code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C1, "Core code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C2, "Erreur Inconnue", kExeBuildOct1999 },
	{ 0x13CE, "Une erreur est apparue pendant %s le jeu : '%s'", kExeBuildOct1999 },
	{ 0x13CF, "sauvegarde", kExeBuildOct1999 },
	{ 0x13D0, "chargement", kExeBuildOct1999 },
	{ 0x13D1, "%d des avertissements sont apparus au moment du lancement du fichier %s. le syst\350me est sans doute instable.\n\nLes avertissements sont attach\351s au fichier d'erreur.", kExeBuildOct1999 },
	{ 0x5A3E, "Bas", kExeBuildNov1999 },
	{ 0x5A3F, "Moyen", kExeBuildNov1999 },
	{ 0x5A40, "Haut", kExeBuildNov1999 },
	{ 0x5A41, "Bas", kExeBuildNov1999 },
	{ 0x5A42, "Moyen", kExeBuildNov1999 },
	{ 0x5A43, "Haut", kExeBuildNov1999 }
};

static const ExeString kExeStringsGerman[] = {
	{ 0x3F2, "(Schnellspeicherung)", kExeBuildOct1999 },
	{ 0x3F3, "[Leer]", kExeBuildOct1999 },
	{ 0x138C, "Das Video %s kann nicht abgespielt werden. M\366glicherweise wurde das Spiel nicht korrekt installiert.", kExeBuildOct1999 },
	{ 0x1389, "Einige Ressource-Dateien wurden nicht auf die Festplatte kopiert (oder k\366nnen dort nicht gefunden werden). Gabriel Knight 3 kann daher nicht gestartet werden.\n\nBitte das Install-Programm auf der CD starten, damit gespielt werden kann.", kExeBuildOct1999 },
	{ 0x138D, "Beim Lesen von einer wichtigen Daten-Quelle (%s) ist ein Fehler aufgetreten. M\366glicherweise m\374ssen Sie Ihren Computer neu starten.", kExeBuildOct1999 },
	{ 0x13BA, "Schreib-Fehler", kExeBuildOct1999 },
	{ 0x13BB, "Lese-Fehler", kExeBuildOct1999 },
	{ 0x13BC, "Speicherdatei kann nicht erstellt werden", kExeBuildOct1999 },
	{ 0x13BD, "Datei nicht gefunden", kExeBuildOct1999 },
	{ 0x13BE, "Unbekanntes Format (keine Speicherdatei von Gabriel Knight 3)", kExeBuildOct1999 },
	{ 0x13BF, "Defekt in der Speicherdatei", kExeBuildOct1999 },
	{ 0x13C0, "Client code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C1, "Core code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C2, "Unbekannter Fehler", kExeBuildOct1999 },
	{ 0x13CE, "Beim %s des Spiels ist ein Fehler aufgetreten: '%s'", kExeBuildOct1999 },
	{ 0x13CF, "Speichern", kExeBuildOct1999 },
	{ 0x13D0, "Laden", kExeBuildOct1999 },
	{ 0x13D1, "Beim %s der Datei '%s' wurden %d Warnungen ausgegeben. Das System ist m\366glicherweise instabil.\n\nWarnungen wurden in der Fehlerdatei ausgegeben.", kExeBuildOct1999 },
	{ 0x5A3E, "Niedrig", kExeBuildNov1999 },
	{ 0x5A3F, "Mittel", kExeBuildNov1999 },
	{ 0x5A40, "Hoch", kExeBuildNov1999 },
	{ 0x5A41, "Niedrig", kExeBuildNov1999 },
	{ 0x5A42, "Mittel", kExeBuildNov1999 },
	{ 0x5A43, "Hoch", kExeBuildNov1999 }
};

static const ExeString kExeStringsItalian[] = {
	{ 0x3F2, "(Salvataggio Rapido)", kExeBuildOct1999 },
	{ 0x3F3, "[vuoto]", kExeBuildOct1999 },
	{ 0x138C, "Impossibile avviare il filmato %s. Forse il gioco non \350 stato installato correttamente.", kExeBuildOct1999 },
	{ 0x1389, "Alcuni file risorsa non sono stati copiati sul disco fisso (o non si trovano), il che impedisce a Gabriel Knight 3 di funzionare.\n\nAvviate il programma di installazione presente sul disco.", kExeBuildOct1999 },
	{ 0x138D, "Si \350 verificato un errore durante la lettura di una risorsa dati fondamentale (%s). Potrebbe essere necessario riavviare il sistema.", kExeBuildOct1999 },
	{ 0x13BA, "Errore di scrittura", kExeBuildOct1999 },
	{ 0x13BB, "Errore di lettura", kExeBuildOct1999 },
	{ 0x13BC, "Impossibile creare un file di salvataggio", kExeBuildOct1999 },
	{ 0x13BD, "File non trovato", kExeBuildOct1999 },
	{ 0x13BE, "Formato non riconosciuto (non \350 un file di salvataggio di Gabriel Knight 3)", kExeBuildOct1999 },
	{ 0x13BF, "Rilevati errori nel file di salvataggio", kExeBuildOct1999 },
	{ 0x13C0, "Client code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C1, "Core code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C2, "Errore sconosciuto", kExeBuildOct1999 },
	{ 0x13CE, "Si \350 verificato un errore nel %s della partita: '%s'", kExeBuildOct1999 },
	{ 0x13CF, "salvataggio", kExeBuildOct1999 },
	{ 0x13D0, "caricamento", kExeBuildOct1999 },
	{ 0x13D1, "Durante il %s' del file '%s, si sono verificati %d errori. Il sistema potrebbe essere instabile.\n\nGli errori sono stati inseriti nel file di registro errori.", kExeBuildOct1999 },
	{ 0x5A3E, "Bassa", kExeBuildNov1999 },
	{ 0x5A3F, "Media", kExeBuildNov1999 },
	{ 0x5A40, "Alta", kExeBuildNov1999 },
	{ 0x5A41, "Bassa", kExeBuildNov1999 },
	{ 0x5A42, "Media", kExeBuildNov1999 },
	{ 0x5A43, "Alta", kExeBuildNov1999 }
};

static const ExeString kExeStringsSpanish[] = {
	{ 0x3F2, "(Almacenamiento r\341pido)", kExeBuildOct1999 },
	{ 0x3F3, "[Vac\355o]", kExeBuildOct1999 },
	{ 0x138C, "No es posible reproducir la pel\355cula %s; es posible que se deba a una instalaci\363n incorrecta del juego.", kExeBuildOct1999 },
	{ 0x1389, "Algunos recursos no se han copiado al disco duro (o no se pueden encontrar), lo cual impide la ejecuci\363n de Gabriel Knight 3.\n\nPara jugar, ejecuta el programa de instalaci\363n del disco.", kExeBuildOct1999 },
	{ 0x138D, "Se ha producido un error mientras se intentaba llevar a cabo la lectura de un recurso cr\355tico de datos (%s). Tal vez sea necesario reiniciar el ordenador.", kExeBuildOct1999 },
	{ 0x13BA, "Error de escritura", kExeBuildOct1999 },
	{ 0x13BB, "Error de lectura", kExeBuildOct1999 },
	{ 0x13BC, "Imposible crear archivo de almacenamiento", kExeBuildOct1999 },
	{ 0x13BD, "Archivo no encontrado", kExeBuildOct1999 },
	{ 0x13BE, "Formato no reconocido (no es un archivo de almacenamiento de Gabriel Knight 3)", kExeBuildOct1999 },
	{ 0x13BF, "Se han detectado da\361os en el archivo de almacenamiento", kExeBuildOct1999 },
	{ 0x13C0, "Client code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C1, "Core code: unable to handle this save file version", kExeBuildOct1999 },
	{ 0x13C2, "Error desconocido", kExeBuildOct1999 },
	{ 0x13CE, "Se ha producido un error al %s el juego: '%s'", kExeBuildOct1999 },
	{ 0x13CF, "guardar", kExeBuildOct1999 },
	{ 0x13D0, "cargar", kExeBuildOct1999 },
	{ 0x13D1, "Mientras se %s el archivo '%s', se han registrado %d avisos. El sistema tal vez sea inestable.\n\nLos avisos se han registrado en el archivo de errores.", kExeBuildOct1999 },
	{ 0x5A3E, "Baja", kExeBuildNov1999 },
	{ 0x5A3F, "Media", kExeBuildNov1999 },
	{ 0x5A40, "Alta", kExeBuildNov1999 },
	{ 0x5A41, "Baja", kExeBuildNov1999 },
	{ 0x5A42, "Media", kExeBuildNov1999 },
	{ 0x5A43, "Alta", kExeBuildNov1999 }
};

static const ExeString kExeStringsPortuguese[] = {
	{ 0x3F2, "(Grava\347\343o r\341pida)", kExeBuildPortuguese },
	{ 0x3F3, "[Vazio]", kExeBuildPortuguese },
	{ 0x138C, "N\343o foi poss\355vel rodar o filme %s, talvez o jogo n\343o tenha sido instalado corretamente.", kExeBuildPortuguese },
	{ 0x1389, "Alguns arquivos de dados n\343o foram copiados para o disco r\355gido (ou n\343o foram encontrados), o que impede a execu\347\343o do Gabriel Knight 3.\n\nPor favor, execute a instala\347\343o antes de jogar.", kExeBuildPortuguese },
	{ 0x138D, "Ocorreu um erro tentando ler um arquivo de dados cr\355tico (%s). Voc\352 pode tentar reiniciar sua m\341quina.", kExeBuildPortuguese },
	{ 0x13BA, "Erro de escrita", kExeBuildPortuguese },
	{ 0x13BB, "Erro de leitura", kExeBuildPortuguese },
	{ 0x13BC, "Imposs\355vel criar arquivo de jogo gravado.", kExeBuildPortuguese },
	{ 0x13BD, "Arquivo n\343o encontrado.", kExeBuildPortuguese },
	{ 0x13BE, "Formato n\343o reconhecido (n\343o \351 um arquivo de jogo do Gabriel Knight 3).", kExeBuildPortuguese },
	{ 0x13BF, "Arquivo de jogo gravado est\341 corrompido.", kExeBuildPortuguese },
	{ 0x13C2, "Erro desconhecido", kExeBuildPortuguese },
	{ 0x13CE, "Ocorreu um erro %s o jogo: '%s'", kExeBuildPortuguese },
	{ 0x13CF, "gravando", kExeBuildPortuguese },
	{ 0x13D0, "carregando", kExeBuildPortuguese },
	{ 0x5A3E, "Baixa", kExeBuildPortuguese },
	{ 0x5A3F, "M\351dia", kExeBuildPortuguese },
	{ 0x5A40, "Alta", kExeBuildPortuguese },
	{ 0x5A41, "Baixa", kExeBuildPortuguese },
	{ 0x5A42, "M\351dia", kExeBuildPortuguese },
	{ 0x5A43, "Alta", kExeBuildPortuguese }
};

// Encoding: cp949 bytes
static const ExeString kExeStringsKorean[] = {
	{ 0x1389, "\xC0\xCF\xBA\xCE \xB5\xA5\xC0\xCC\xC5\xCD \xC6\xC4\xC0\xCF\xB5\xE9\xC0\xCC \xC7\xCF\xB5\xE5 \xB5\xF0\xBD\xBA\xC5\xA9\xBF\xA1 \xBA\xB9\xBB\xE7\xB5\xC7\xC1\xF6 \xBE\xCA\xBE\xD2\xBD\xC0\xB4\xCF\xB4\xD9(\xC8\xA4\xC0\xBA \xC6\xC4\xC0\xCF\xB5\xE9\xC0\xBB \xC3\xA3\xC1\xF6 \xB8\xF8\xC7\xDF\xBD\xC0\xB4\xCF\xB4\xD9). \xC0\xCC \xC6\xC4\xC0\xCF\xB5\xE9\xC0\xCC \xBE\xF8\xC0\xCC\xB4\xC2 \xB0\xD4\xC0\xD3\xC0\xBB \xBD\xC7\xC7\xE0\xC7\xD2 \xBC\xF6 \xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9.\n\n\xB0\xD4\xC0\xD3\xC0\xBB \xB4\xD9\xBD\xC3 \xBC\xB3\xC4\xA1\xC7\xD8\xBA\xB8\xBC\xBC\xBF\xE4.", kExeBuildKorean },
	{ 0x138C, "\xB5\xBF\xBF\xB5\xBB\xF3 %s\xC0\xBB(\xB8\xA6) \xC0\xE7\xBB\xFD\xC7\xD2 \xBC\xF6 \xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9. \xB0\xD4\xC0\xD3\xC0\xCC \xC1\xA6\xB4\xEB\xB7\xCE \xBC\xB3\xC4\xA1\xB5\xC7\xC1\xF6 \xBE\xCA\xBE\xD2\xC0\xBB \xBC\xF6 \xC0\xD6\xBD\xC0\xB4\xCF\xB4\xD9.", kExeBuildKorean },
	{ 0x138D, "\xC1\xDF\xBF\xE4\xC7\xD1 \xB5\xA5\xC0\xCC\xC5\xCD \xC6\xC4\xC0\xCF (%s)\xC0\xBB \xC0\xD0\xBE\xEE\xB5\xE9\xC0\xCC\xB4\xC2 \xB5\xB5\xC1\xDF \xBF\xC0\xB7\xF9\xB0\xA1 \xB9\xDF\xBB\xFD\xC7\xCF\xBF\xB4\xBD\xC0\xB4\xCF\xB4\xD9. \xC4\xC4\xC7\xBB\xC5\xCD\xB8\xA6 \xC0\xE7\xBA\xCE\xC6\xC3\xC7\xCF\xBD\xCA\xBD\xC3\xBF\xC0.", kExeBuildKorean },
	{ 0x13BA, "\xBE\xB2\xB1\xE2 \xBF\xC0\xB7\xF9", kExeBuildKorean },
	{ 0x13BB, "\xC0\xD0\xB1\xE2 \xBF\xC0\xB7\xF9", kExeBuildKorean },
	{ 0x13BC, "\xC0\xFA\xC0\xE5 \xC6\xC4\xC0\xCF\xC0\xBB \xB8\xB8\xB5\xE9 \xBC\xF6 \xBE\xF8\xBD\xC0\xB4\xCF\xB4\xD9.", kExeBuildKorean },
	{ 0x13BD, "\xC6\xC4\xC0\xCF\xC0\xCC \xC1\xB8\xC0\xE7\xC7\xCF\xC1\xF6 \xBE\xCA\xBD\xC0\xB4\xCF\xB4\xD9.", kExeBuildKorean },
	{ 0x13BE, "\xBE\xCB \xBC\xF6 \xBE\xF8\xB4\xC2 \xC6\xC4\xC0\xCF \xC7\xFC\xBD\xC4 (\xB0\xA1\xBA\xEA\xB8\xAE\xBF\xA4 \xB3\xAA\xC0\xCC\xC6\xAE 3 \xC0\xFA\xC0\xE5 \xC6\xC4\xC0\xCF\xC0\xCC \xBE\xC6\xB4\xD4)", kExeBuildKorean },
	{ 0x13BF, "\xC0\xFA\xC0\xE5\xB5\xC8 \xC6\xC4\xC0\xCF\xBF\xA1 \xBF\xC0\xB7\xF9\xB0\xA1 \xB9\xDF\xB0\xDF\xB5\xC7\xBE\xFA\xBD\xC0\xB4\xCF\xB4\xD9.", kExeBuildKorean },
	{ 0x13C0, "\xC5\xAC\xB6\xF3\xC0\xCC\xBE\xF0\xC6\xAE \xC4\xDA\xB5\xE5: \xC0\xFA\xC0\xE5 \xC6\xC4\xC0\xCF\xC0\xC7 \xB9\xF6\xC0\xFC\xC0\xBB \xBE\xCB \xBC\xF6 \xBE\xF8\xC0\xBD", kExeBuildKorean },
	{ 0x13C1, "\xC1\xD6 \xC4\xDA\xB5\xE5: \xC0\xFA\xC0\xE5 \xC6\xC4\xC0\xCF\xC0\xC7 \xB9\xF6\xC0\xFC\xC0\xBB \xBE\xCB \xBC\xF6 \xBE\xF8\xC0\xBD.", kExeBuildKorean },
	{ 0x13C2, "\xBE\xCB \xBC\xF6 \xBE\xF8\xB4\xC2 \xBF\xC0\xB7\xF9", kExeBuildKorean },
	{ 0x13CE, "\xB0\xD4\xC0\xD3\xC0\xBB %s \xC7\xCF\xB4\xC2 \xB5\xBF\xBE\xC8 \xBF\xC0\xB7\xF9\xB0\xA1 \xBB\xFD\xB1\xE8: '%s'", kExeBuildKorean },
	{ 0x13CF, "\xC0\xFA\xC0\xE5\xC1\xDF", kExeBuildKorean },
	{ 0x13D0, "\xB7\xCE\xB5\xF9\xC1\xDF", kExeBuildKorean },
	{ 0x13D1, "\xC6\xC4\xC0\xCF\xC0\xBB %s \xC7\xCF\xB4\xC2 \xB5\xBF\xBE\xC8(\xC6\xC4\xC0\xCF\xB8\xED '%s'), %d \xB0\xB3\xC0\xC7 \xB0\xE6\xB0\xED\xB0\xA1 \xB1\xE2\xB7\xCF\xB5\xC7\xBE\xFA\xBD\xC0\xB4\xCF\xB4\xD9. \xBD\xC3\xBD\xBA\xC5\xDB\xC0\xCC \xBA\xD2\xBE\xC8\xC1\xA4\xC7\xD1 \xB0\xCD \xB0\xB0\xBD\xC0\xB4\xCF\xB4\xD9.\n\n\xB0\xE6\xB0\xED \xB1\xE2\xB7\xCF\xC0\xBA \xBF\xC0\xB7\xF9 \xC6\xC4\xC0\xCF\xBF\xA1 \xB1\xE2\xB7\xCF\xB5\xC7\xBE\xFA\xBD\xC0\xB4\xCF\xB4\xD9.", kExeBuildKorean }
};

static const ExeString kExeStringsChinese[] = {
	{ 0x5A3E, "UBI21", kExeBuildChinese },
	{ 0x5A3F, "UBI22", kExeBuildChinese },
	{ 0x5A40, "UBI23", kExeBuildChinese },
	{ 0x5A41, "UBI21", kExeBuildChinese },
	{ 0x5A42, "UBI22", kExeBuildChinese },
	{ 0x5A43, "UBI23", kExeBuildChinese }
};

static const float kDegreesToRadians = 0.017453292f;
static const double kMaxAngleDegrees = 1.0e9;

Registry *Gk3Engine::getRegistry() const {
	return _registry;
}

Common::String Gk3Engine::getMappedString(const char *section, const char *key, bool reportMissing) {
	Common::String value;

	if (_stringsConfig->setSection(section)) {
		if (!_stringsConfig->getString(key, &value) && reportMissing && isDeveloperMode())
			warning("String mapping for [%s] '%s' does not exist.", section, key);
	} else if (isDeveloperMode()) {
		warning("String mapping section '%s' does not exist.", section);
	}

	return value;
}

Common::String Gk3Engine::getStringDefaultSection(const char *key, bool reportMissing) {
	return getMappedString("", key, reportMissing);
}

bool Gk3Engine::hasStringMapping(const char *section, const char *key) {
	if (_stringsConfig->setSection(section))
		return _stringsConfig->hasKey(key);

	if (isDeveloperMode())
		warning("String mapping section '%s' does not exist.", section);

	return false;
}

Common::String Gk3Engine::getSpriteName(int handle) {
	char buffer[52];

	buffer[0] = 0;
	copySpriteName(handle, buffer, 50);
	return Common::String(buffer);
}

Common::String Gk3Engine::getAnimName(int handle) {
	char buffer[32];

	buffer[0] = 0;
	getAnimName(handle, buffer, 32);
	return Common::String(buffer);
}

Common::String Gk3Engine::getModelName(int model) {
	char buffer[32];

	buffer[0] = 0;
	getModelName(model, buffer, 32);
	return Common::String(buffer);
}

bool Gk3Engine::saveSpriteToFile(int handle, const char *path, int mode) {
	if (mode != 1)
		return saveSprite(handle, path, mode);

	Common::String developerPath = Common::String::format("p:\\content\\ambient maps\\%s.bmp", getSpriteName(handle).c_str());
	return saveSprite(handle, developerPath.c_str(), 1);
}

void Gk3Engine::setCurrentDisc(int disc, int unused) {
	if (disc)
		_currentDisc = disc;
}

int Gk3Engine::getCurrentDisc() const {
	return _currentDisc;
}

bool Gk3Engine::verifyDiscFiles(int disc, Common::String *missingName) {
	return true;
}

void Gk3Engine::addSearchDirectory(const char *paths, bool custom) {
	PathFileMgr **manager = custom ? &_customPathMgr : &_defaultPathMgr;
	if (!*manager) {
		*manager = new PathFileMgr();
		_fileMgr->insertManager(0, *manager);
		(*manager)->reset();
	}

	showInvalidPathsError((*manager)->prependCustomPaths(paths));
}

void Gk3Engine::addDirectoryIfNetPathAllowed(const char *netPath) {
	if (_registry->getAllowNetPath())
		addSearchDirectory(netPath, false);
}

void Gk3Engine::resetPathMgrs() {
	if (_customPathMgr)
		_customPathMgr->reset();

	_defaultPathMgr->reset();
}

void Gk3Engine::indexAllPaths() {
	if (_customPathMgr)
		_customPathMgr->indexAll();

	_defaultPathMgr->indexAll();
}

Common::String Gk3Engine::getExeString(int32 id) {
	const ExeString *table = nullptr;
	uint32 count = 0;

	if (g_engine->isPortugueseBuild()) {
		table = kExeStringsPortuguese;
		count = ARRAYSIZE(kExeStringsPortuguese);
	} else if (g_engine->isKoreanBuild()) {
		table = kExeStringsKorean;
		count = ARRAYSIZE(kExeStringsKorean);
	} else if (g_engine->isChineseBuild()) {
		table = kExeStringsChinese;
		count = ARRAYSIZE(kExeStringsChinese);
	}

	switch (g_engine->_languageLetter) {
	case 'F':
		table = kExeStringsFrench;
		count = ARRAYSIZE(kExeStringsFrench);
		break;
	case 'G':
		table = kExeStringsGerman;
		count = ARRAYSIZE(kExeStringsGerman);
		break;
	case 'I':
		table = kExeStringsItalian;
		count = ARRAYSIZE(kExeStringsItalian);
		break;
	case 'S':
		table = kExeStringsSpanish;
		count = ARRAYSIZE(kExeStringsSpanish);
		break;
	default:
		break;
	}

	for (uint32 i = 0; i < count; i++) {
		if (table[i].id == id && table[i].minBuild <= g_engine->_exeBuild)
			return table[i].text;
	}

	for (uint32 i = 0; i < ARRAYSIZE(kExeStringsEnglish); i++) {
		if (kExeStringsEnglish[i].id == id)
			return kExeStringsEnglish[i].text;
	}

	warning("Gk3Engine::getExeString(): string 0x%X is not in the table", id);
	return Common::String();
}

Common::CodePage Gk3Engine::getTextCodePage() const {
	if (isKoreanBuild())
		return Common::kWindows949;

	if (isChineseBuild())
		return Common::kWindows936;

	return Common::kWindows1252;
}

Common::String Gk3Engine::toUtf8(const Common::String &text) {
	return Common::U32String(text, g_engine->getTextCodePage()).encode(Common::kUtf8);
}

Common::String Gk3Engine::encodeInputCharacter(uint32 character) const {
	Common::U32String text;

	text += (Common::u32char_type_t)character;
	return text.encode(getTextCodePage());
}

void Gk3Engine::loadHzk13() {
	Common::FSNode gameDirectory(ConfMan.getPath("path"));
	Common::String directoryPath = gameDirectory.getPath().toString();

	if (directoryPath.size() > 1 && directoryPath.lastChar() == '/')
		directoryPath.deleteLastChar();

	Common::SeekableReadStream *stream = Common::FSNode(Common::Path(PathFileMgr::resolveCase(directoryPath + "/Hzk13", nullptr))).createReadStream();
	if (!stream)
		error("Gk3Engine::loadHzk13(): the font file Hzk13 is missing from the game directory");

	uint32 size = stream->size();

	_hzk13Size = size;
	_hzk13 = new byte[size];

	if (stream->read(_hzk13, size) != size)
		error("Gk3Engine::loadHzk13(): the font file Hzk13 cannot be read");

	delete stream;
}

bool Gk3Engine::stringsEqual(const char *first, const char *second, uint32 maxCount) {
	const char *firstText = first ? first : "";
	const char *secondText = second ? second : "";

	if (maxCount == kNoStringLimit)
		return strcmp(firstText, secondText) == 0;

	return strncmp(firstText, secondText, maxCount) == 0;
}

bool Gk3Engine::stringsDiffer(const char *first, const char *second, uint32 maxCount) {
	const char *firstText = first ? first : "";
	const char *secondText = second ? second : "";

	if (maxCount == kNoStringLimit)
		return strcmp(firstText, secondText) != 0;

	return strncmp(firstText, secondText, maxCount) != 0;
}

bool Gk3Engine::isBlankLine(const char *text) {
	const char *current = text;
	while (*current == ' ' || *current == '\t' || *current == '\n' || *current == '\r')
		current++;

	return *current == '\0';
}

bool Gk3Engine::isCommentLine(const char *text) {
	return text[0] == '/' && text[1] == '/';
}

int Gk3Engine::parseNoun(const char *name) {
	int noun = 0;

	stringToNoun(name, &noun);
	return noun;
}

bool Gk3Engine::isValidTimeblock(int timeblock) {
	return timeblock >= 0 && timeblock <= 17;
}

bool Gk3Engine::isDay1Timeblock(int timeblock) {
	return timeblock >= 1 && timeblock < 6;
}

bool Gk3Engine::isDay2Timeblock(int timeblock) {
	return timeblock >= 6 && timeblock < 12;
}

bool Gk3Engine::isDay3Timeblock(int timeblock) {
	return timeblock >= 12;
}

char *Gk3Engine::splitTokens(char *text, const char *delimiters) {
	char *current = text ? text : _splitCursor;
	if (!current)
		return nullptr;

	while (*current && strchr(delimiters, *current))
		current++;

	if (!*current) {
		_splitCursor = current;
		return nullptr;
	}

	char *start = current;

	while (*current && !strchr(delimiters, *current))
		current++;

	if (*current) {
		*current = '\0';
		current++;
	}

	_splitCursor = current;
	return start;
}

char *Gk3Engine::nextCommaToken(char *line) {
	if (line)
		_commaTokenCursor = line;

	if (!_commaTokenCursor)
		return nullptr;

	while (Common::isSpace(*_commaTokenCursor))
		_commaTokenCursor++;

	char *start = _commaTokenCursor;
	bool insideBraces = false;
	bool finished = false;
	while (*_commaTokenCursor && !finished) {
		switch (*_commaTokenCursor) {
		case '\n':
			*_commaTokenCursor = '\0';
			finished = true;
			break;
		case ',':
			if (!insideBraces) {
				*_commaTokenCursor = '\0';
				finished = true;
			}

			break;
		case '{':
			insideBraces = true;
			break;
		case '}':
			insideBraces = false;
			break;
		default:
			break;
		}

		_commaTokenCursor++;
	}

	if (!*_commaTokenCursor)
		_commaTokenCursor = nullptr;

	return start;
}

void Gk3Engine::setLineSource(const char *fileName, int32 lineNumber) {
	_lineFileName = fileName;
	_lineNumber = lineNumber;
}

bool Gk3Engine::parseFirstToken(char *token, char *destination) {
	char *part = splitTokens(token, ",=\n");
	if (!part)
		return false;

	while (*part && Common::isSpace(*part))
		part++;

	int32 end = (int32)strlen(part) - 1;
	while (end > 0 && Common::isSpace(part[end]))
		end--;

	part[end + 1] = '\0';
	Common::strlcpy(destination, part, kLineTokenSize);
	return true;
}

bool Gk3Engine::parseNextToken(char *destination) {
	char *part = splitTokens(nullptr, ",\n");
	if (!part)
		return false;

	while (*part && Common::isSpace(*part))
		part++;

	int32 end = (int32)strlen(part) - 1;
	while (end > 0 && Common::isSpace(part[end]))
		end--;

	part[end + 1] = '\0';
	Common::strlcpy(destination, part, kLineTokenSize);
	return true;
}

bool Gk3Engine::parseFloat(float *value) {
	char *part = splitTokens(nullptr, ",\n");
	if (!part)
		return false;

	*value = parseFloat(part);
	return true;
}

bool Gk3Engine::parseAngle(float *value) {
	if (!parseFloat(value))
		return false;

	double angle = *value;
	if (angle >= kMaxAngleDegrees || angle <= -kMaxAngleDegrees) {
		warning("Gk3Engine::parseAngle(): angle %f is out of range", angle);
		angle = 0.0;
	}

	while (angle >= 180.0)
		angle -= 360.0;

	while (angle <= -180.0)
		angle += 360.0;

	*value = chopMul(angle, kDegreesToRadians);
	return true;
}

bool Gk3Engine::parseVec2(Vec2 *value) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	float x = parseFloat(first);
	char *second = splitTokens(nullptr, "}");
	if (!second)
		return false;

	float y = parseFloat(second);

	value->x = x;
	value->y = y;
	return true;
}

bool Gk3Engine::parseAngle2(Vec2 *value) {
	if (!parseVec2(value))
		return false;

	double first = value->x;
	if (first >= kMaxAngleDegrees || first <= -kMaxAngleDegrees) {
		warning("Gk3Engine::parseAngle2(): angle %f is out of range", first);
		first = 0.0;
	}

	while (first >= 180.0)
		first -= 360.0;

	while (first <= -180.0)
		first += 360.0;

	value->x = chopMul(first, kDegreesToRadians);

	double second = value->y;
	if (second >= kMaxAngleDegrees || second <= -kMaxAngleDegrees) {
		warning("Gk3Engine::parseAngle2(): angle %f is out of range", second);
		second = 0.0;
	}

	while (second >= 180.0)
		second -= 360.0;

	while (second <= -180.0)
		second += 360.0;

	value->y = chopMul(second, kDegreesToRadians);
	return true;
}

bool Gk3Engine::parseVec3(Vec3 *value) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	float x = parseFloat(first);
	char *second = splitTokens(nullptr, ",");
	if (!second)
		return false;

	float y = parseFloat(second);
	char *third = splitTokens(nullptr, "}");
	if (!third)
		return false;

	float z = parseFloat(third);

	value->x = x;
	value->y = y;
	value->z = z;
	return true;
}

bool Gk3Engine::parseRect4(Vec4 *value) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	float minX = parseFloat(first);
	char *second = splitTokens(nullptr, ",");
	if (!second)
		return false;

	float minY = parseFloat(second);
	char *third = splitTokens(nullptr, ",");
	if (!third)
		return false;

	float maxX = parseFloat(third);
	char *fourth = splitTokens(nullptr, "}");
	if (!fourth)
		return false;

	float maxY = parseFloat(fourth);

	value->minX = minX;
	value->minY = minY;
	value->maxY = maxY;
	value->maxX = maxX;
	value->sortCorners();
	return true;
}

bool Gk3Engine::parseInt(int32 *value) {
	char *part = splitTokens(nullptr, ",\n");
	if (!part)
		return false;

	*value = atoi(part);
	return true;
}

bool Gk3Engine::parseInt2(int32 *values) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	int32 x = atoi(first);
	char *second = splitTokens(nullptr, "}");
	if (!second)
		return false;

	int32 y = atoi(second);

	values[0] = x;
	values[1] = y;
	return true;
}

bool Gk3Engine::parseRect(Rect *rect) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	int32 left = atoi(first);
	char *second = splitTokens(nullptr, ",");
	if (!second)
		return false;

	int32 top = atoi(second);
	char *third = splitTokens(nullptr, ",");
	if (!third)
		return false;

	int32 right = atoi(third);
	char *fourth = splitTokens(nullptr, "}");
	if (!fourth)
		return false;

	int32 bottom = atoi(fourth);

	rect->left = left;
	rect->top = top;
	rect->right = right;
	rect->bottom = bottom;
	return true;
}

} // End of namespace Gk3
