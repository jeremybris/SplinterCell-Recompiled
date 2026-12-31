#include "common/language.h"

#include <unordered_map>

#include "app/app.h"
#include "app/panel.h"

namespace language {
namespace {

bool g_french = false;

// The settings themselves (common/, the RECOMP tab and the F10 panel) stay English
const std::unordered_map<std::string, std::string> kFrenchTexts = {
    // quit_button.cpp, mission_failed.cpp
    {"QUIT GAME", "QUITTER LE JEU"},
    {"Are you sure you want to quit the game?", "Voulez-vous vraiment quitter le jeu ?"},
    {"LOAD THE LAST SAVE", "CHARGER LA DERNIERE SAUVEGARDE"},
    {"LOAD A GAME", "CHARGER UNE PARTIE"},
    {"RESTART THE MISSION", "RECOMMENCER LA MISSION"},
    {"QUIT TO THE MAIN MENU", "RETOUR AU MENU PRINCIPAL"},
    {"Restart the mission from its beginning?", "Recommencer la mission depuis le début ?"},
    {"Quit to the main menu?", "Aller au menu principal ?"},
    // the panel's questions, as the RECOMP tab shows them
    {"Going higher than 60 f.p.s. may break the physics and A.I.", "Dépasser 60 images par seconde peut perturber la physique et l'I.A."},
    {"The language changes with the next level, or when the game is started again.",
     "La langue changera au prochain niveau, ou au prochain lancement du jeu."},
    // checkpoint.cpp, pause_page.cpp, hud_goal.cpp, elite.cpp
    {"LATEST: ", "DERNIER : "},
    {"Profile: ", "Profil : "},
    {"Difficulty: ", "Difficulté : "},
    {"Normal", "Normale"},
    {"Hard", "Difficile"},
    {"Elite", "Elite"},
    {"This door's keypad code is: ", "Le code de cette porte est : "},
    {"One alarm ends the mission until you reach the server.", "Une seule alarme met fin à la mission tant que vous n'avez pas atteint le serveur."},
    // profile_mode.cpp, permadeath.cpp
    {"Rules: Elite", "Règles : Elite"},
    {"Rules: Permadeath", "Règles : Mort définitive"},
    {"Rules: Elite and Permadeath", "Règles : Elite et mort définitive"},
    {" (Permadeath)", " (Mort définitive)"},
    {"Permadeath: this profile starts over", "Mort définitive : ce profil repart de zéro"},
    {"Permadeath: a mission failed after the training ends this profile's progress. Its checkpoints go too. Make it?",
     "Mort définitive : une mission ratée après l'entraînement efface la progression et les check points de ce profil. Le créer ?"},
    // binoculars.cpp
    {"SW", "SO"},
    {"W", "O"},
    {"NW", "NO"},
    // stats_screen.cpp
    {"MISSION STATISTICS", "STATISTIQUES DE LA MISSION"},
    {"ACHIEVEMENTS ", "SUCCES "},
    {"Mission Information", "Infos mission"},
    {"Mission:", "Mission :"},
    {"Time:", "Durée :"},
    {"Difficulty:", "Difficulté :"},
    {"Alarm Statistics", "Alarmes"},
    {"Times Identified as Intruder:", "Fois identifié comme intrus :"},
    {"Bodies Found:", "Corps découverts :"},
    {"Alarms Triggered:", "Alarmes déclenchées :"},
    {"Enemy Statistics", "Ennemis"},
    {"Enemies Knocked Out:", "Ennemis assommés :"},
    {"Enemies Injured:", "Ennemis blessés :"},
    {"Enemies Killed:", "Ennemis tués :"},
    {"Civilian Statistics", "Civils"},
    {"Civilians Knocked Out:", "Civils assommés :"},
    {"Civilians Injured:", "Civils blessés :"},
    {"Civilians Killed:", "Civils tués :"},
    {"Miscellaneous Statistics", "Divers"},
    {"Bullets Fired:", "Balles tirées :"},
    {"Lights Destroyed:", "Lumières détruites :"},
    {"Objects Destroyed:", "Objets détruits :"},
    {"Locks Picked:", "Serrures crochetées :"},
    {"Locks Destroyed:", "Serrures détruites :"},
    {"Medkits Used:", "Trousses de soins utilisées :"},
    {"GHOST RATING: ", "NOTE FANTOME : "},
    {"STEALTH RATING: ", "NOTE DISCRETION : "},
    {"CHEATS ACTIVE", "TRICHE ACTIVE"},
    {"Not recorded: not begun at the first part", "Non enregistré : mission non commencée à la première partie"},
    {"Best: ", "Record : "},
    {"LEFT / RIGHT: Page    ", "GAUCHE / DROITE : Page    "},
    {"LEFT / RIGHT: Achievements    ", "GAUCHE / DROITE : Succès    "},
    {": Back", " : Retour"},
    {": Continue", " : Continuer"},
    {": Statistics", " : Statistiques"},
    {": Achievements", " : Succès"},
    // the missions' names, as the game's slots have them
    {"Training", "Entraînement"},
    {"Police Station", "Poste de Police"},
    {"Defense Ministry", "Ministère défense"},
    {"Oil Refinery", "Raffinerie de pétrole"},
    {"CIA HQ", "QG de la CIA"},
    {"Chinese Embassy", "Ambassade de Chine"},
    {"Chinese Embassy 2", "Ambassade de Chine 2"},
    {"Presidential Palace", "Palais présidentiel"},
    // achievements.cpp. Their names stay
    {"Achievement: ", "Succès : "},
    {"Unlocked", "Débloqué"},
    {"Complete the game with Elite and Permadeath.", "Terminer le jeu en Elite et en mort définitive."},
    {"Achieve a 100% Ghost Rating in all missions.", "Avoir 100% en note Fantôme à toutes les missions."},
    {"Complete all missions without raising an alarm even once.", "Terminer toutes les missions sans aucune alarme."},
    {"Complete the game with no more than 3 killed per mission.", "Terminer le jeu avec 3 tués au plus par mission."},
    {"Complete the game on Hard difficulty.", "Terminer le jeu en difficulté Difficile."},
    {"Complete the game without using any medkits.", "Terminer le jeu sans utiliser de trousse de soins."},
    {"Complete the game on Normal difficulty.", "Terminer le jeu en difficulté Normale."},
    {"Complete the game without dying more than 5 times.", "Terminer le jeu sans mourir plus de 5 fois."},
    {"Complete the Police Station mission.", "Terminer la mission du poste de police."},
    {"Complete the Defense Ministry mission.", "Terminer la mission du ministère de la défense."},
    {"Complete the Oil Refinery mission.", "Terminer la mission de la raffinerie de pétrole."},
    {"Complete the CIA Headquarters mission.", "Terminer la mission du QG de la CIA."},
    {"Complete the Kalinatek mission.", "Terminer la mission Kalinatek."},
    {"Complete the Chinese Embassy mission.", "Terminer la mission de l'ambassade de Chine."},
    {"Complete the Abattoir mission.", "Terminer la mission de l'abattoir."},
    {"Complete the second Chinese Embassy mission.", "Terminer la seconde mission de l'ambassade de Chine."},
    {"Complete the Presidential Palace mission.", "Terminer la mission du palais présidentiel."},
    {"Pick the locks on 25 doors.", "Crocheter les serrures de 25 portes."},
    {"Collect data sticks from 47 computer terminals.", "Prendre les cartes mémoire de 47 ordinateurs."},
    {"Put down 10 enemies on their way to the alarm.", "Neutraliser 10 ennemis en route vers l'alarme."},
    {"Get 25 headshots.", "Réussir 25 tirs à la tête."},
    {"Perform 100 captures.", "Effectuer 100 captures."},
    {"Take out 13 opponents by jumping on them from above.", "Neutraliser 13 adversaires en leur sautant dessus."},
    {"Kill 11 enemies with grenades.", "Tuer 11 ennemis à la grenade."},
    {"Destroy 25 lights.", "Détruire 25 lumières."},
    {"Destroy 25 security cameras.", "Détruire 25 caméras de surveillance."},
    {"Interrogate 5 victims.", "Interroger 5 victimes."},
    {"Disarm 15 wall mines.", "Désamorcer 15 mines murales."},
    {"Deactivate 10 turrets.", "Désactiver 10 tourelles."},
    {"Complete the Kalinatek mission using only the 5.7mm Pistol.", "Terminer Kalinatek avec le seul pistolet SC 5.72mm."},
    {"Take out 10 enemies using the Sticky Shocker.", "Neutraliser 10 ennemis avec l'électrocuteur."},
    {"Peek under 10 doors.", "Regarder sous 10 portes."},
    {"Capture 10 enemies investigating disturbances.", "Capturer 10 ennemis venus voir ce qui se passe."},
    {"Complete the Training mission without failing.", "Terminer l'entraînement sans échouer."},
    {"Complete the Police Station mission without firing a bullet.", "Terminer le poste de police sans tirer une balle."},
    {"Complete the Training mission.", "Terminer l'entraînement."},
    {"Complete the Oil Refinery mission without losing health.", "Terminer la raffinerie sans perdre de santé."},
    {"Collect 50 data sticks.", "Récupérer 50 cartes mémoire."},
    {"Complete the game without dying.", "Terminer le jeu sans mourir."},
    {"Complete the game on Elite difficulty.", "Terminer le jeu en difficulté Elite."},
    {"Complete the game without firing the SC-20K's bullets.", "Terminer le jeu sans tirer une balle du SC-20K."},
    {"Complete the game without dying more than 3 times.", "Terminer le jeu sans mourir plus de 3 fois."},
    {"Put enemies down in a mission and have none of them found.", "Finir une mission avec des ennemis à terre, aucun trouvé."},
    {"Kill 10 enemies in a row without dying.", "Tuer 10 ennemis de suite sans mourir."},
    {"Destroy 50 lights.", "Détruire 50 lumières."},
    {"Complete a mission after 3 alarms (2 on Elite).", "Terminer une mission après 3 alarmes (2 en Elite)."},
    {"Grab 10 enemies as soon as they switch on the lights.", "Saisir 10 ennemis dès qu'ils allument la lumière."},
    {"Look under 13 doors in all 3 vision modes, then open them.", "Regarder sous 13 portes en 3 visions, puis les ouvrir."},
    {"Bypass 5 security cameras by jamming them.", "Passer 5 caméras de surveillance en les brouillant."},
    {"Deactivate 5 turrets.", "Désactiver 5 tourelles."},
    {"Take out 10 enemies with headshots in Sniper mode.", "Réussir 10 tirs à la tête en mode Sniper."},
    {"Kill 50 enemies with a single headshot.", "Tuer 50 ennemis chacun d'un seul tir à la tête."},
    {"Use 10 medkits.", "Utiliser 10 trousses de soins."},
    {"Achieve a 100% Stealth Rating in all missions.", "Avoir 100% en note Discrétion à toutes les missions."},
    {"Complete a mission without being detected.", "Terminer une mission sans être détecté."},
    {"Snipe 10 enemies in Thermal Vision.", "Abattre 10 ennemis au Sniper en vision thermique."},
    {"Help the dying technician in the Kalinatek mission.", "Aider le technicien mourant de la mission Kalinatek."},
};

// this file's UTF-8, which here needs no more than two bytes a character
std::string Latin1(const std::string& s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        const uint8_t c = uint8_t(s[i]);
        if (c < 0x80 || i + 1 == s.size()) out += char(c);
        else out += char((c & 0x03) << 6 | (uint8_t(s[++i]) & 0x3F));
    }
    return out;
}

}  // namespace

uint32_t setting = kEnglish;

void Start() { g_french = setting == kFrench; }

bool French() { return g_french; }

uint32_t Console() {
    constexpr uint32_t kXcEnglish = 1, kXcFrench = 4;
    return g_french ? kXcFrench : kXcEnglish;
}

// the player may wonder why nothing happens
static void Tell() {
    if ((setting == kFrench) != g_french) app::panel::Warn("The language changes with the next level, or when the game is started again.");
}

void Restore() {
    setting = kEnglish;
    Tell();
}

void Row() {
    const bool french = setting == kFrench;
    if (!app::panel::OptionRow("LANGUAGE", french ? "FRENCH" : "ENGLISH")) return;
    setting = french ? kEnglish : kFrench;
    app::Save();
    Tell();
}

std::string Text(const std::string& english) {
    if (!g_french) return english;
    const auto it = kFrenchTexts.find(english);
    return it == kFrenchTexts.end() ? english : Latin1(it->second);
}

}  // namespace language
