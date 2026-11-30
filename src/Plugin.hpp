#include <float.h>
#include "Keys.hpp"
#include "job/Jobs.hpp"
#include "job/Workflow.hpp"
#include "job/MenuLayout.hpp"
#include "job/Wizards.hpp"
#include "calc/Docx.hpp"
#include "calc/TexDecode.hpp"
#include "calc/TexColors.hpp"
#include "calc/UiSettings.hpp"
#include "calc/ProjectReport.hpp"
#include "calc/Sketch.hpp"
#include "job/Help.hpp"

// Kolejność ma znaczenie: moduły silnika nie includują siebie nawzajem (bez strażników include).
#include "engine/Panels.hpp"
#include "engine/Placement.hpp"
#include "engine/ControlNet.hpp"
#include "engine/Scope.hpp"
#include "engine/Menu.hpp"
#include "engine/World.hpp"
#include "engine/PoleFine.hpp"
#include "engine/TachyView.hpp"
#include "engine/ControlLabel.hpp"
#include "engine/MapView.hpp"
#include "engine/LevelView.hpp"
#include "engine/Export.hpp"
#include "engine/TextInput.hpp"
#include "engine/ProjectState.hpp"
#include "engine/FieldBookView.hpp"
#include "engine/FieldBookEdit.hpp"
#include "engine/Controller.hpp"
#include "engine/ProjectUi.hpp"

namespace GOTHIC_NAMESPACE
{
    // diagnostyka: konstruktor statyczny wykonuje się przy załadowaniu DLL przez Union
    struct LvLoadProbe { LvLoadProbe() { SvTrace( "1. DLL zaladowana" ); } } lvLoadProbe;

    // Gothic ustawia x87 na 24-bitowa mantyse (float); wtedy suma 5 500 000 m + szum jest zaokraglana do 0,5 m (osnowa, wspolrzedne).
    // Na czas kodu wtyczki wlaczamy 53 bity (double) i przywracamy ustawienie gry przed oryginalna funkcja silnika.
    struct FpDouble {
        unsigned old = 0; bool ok = false;
        FpDouble() { ok = _controlfp_s( &old, 0, 0 ) == 0 && _controlfp_s( nullptr, _PC_53, _MCW_PC ) == 0; }
        ~FpDouble() { if ( ok ) _controlfp_s( nullptr, old, _MCW_PC ); }
    };

    // Pętla klatki: zCWorld::Render (sprawdzone w grze). Tylko dla świata gry, nie dla podglądów przedmiotów.
    // ControllerTick() przed oryginałem, żeby zbliżenie lunety (FOV) obowiązywało w tej samej klatce.
    // Zapis gry w trakcie roboty: stan roboty trafia do GothicSurveying/stan_slot<N>.txt; wczytanie zapisu wznawia robote (patrz ControllerTick).
    auto oCGame_WriteSavegame_Ivk = Union::CreateHook(ADDRESS_OF(&oCGame::WriteSavegame), &oCGame::WriteSavegame_Hooked);
    void oCGame::WriteSavegame_Hooked( int slot, int flag )
    {
        (this->*oCGame_WriteSavegame_Ivk)( slot, flag );
        FpDouble fp;
        CtrlSaveJobState( slot );
    }
    auto oCGame_LoadSavegame_Ivk = Union::CreateHook(ADDRESS_OF(&oCGame::LoadSavegame), &oCGame::LoadSavegame_Hooked);
    void oCGame::LoadSavegame_Hooked( int slot, int flag )
    {
        gPendingLoadSlot = slot;
        (this->*oCGame_LoadSavegame_Ivk)( slot, flag );
    }
    auto zCWorld_Render_Ivk = Union::CreateHook(ADDRESS_OF(&zCWorld::Render), &zCWorld::Render_Hooked);
    void zCWorld::Render_Hooked( zCCamera& cam )
    {
        if ( this == ogame->GetWorld() ) { FpDouble fp; ControllerTick(); }
        (this->*zCWorld_Render_Ivk)( cam );
    }
}
