// Widok przez lunetę niwelatora: kamera w osi lunety, zbliżenie, krzyż i kreski dalmiercze, obrót, wybór łaty pod kreską,
// wpisywanie odczytu środkowej kreski i szybki obrót na łatę wstecz / wprzód (dalmierz liczy się sam w robocie). Dołączane raz z Plugin.hpp, bez strażnika include.
#include <cmath>
#include <functional>
#include <vector>
#include "calc/LevelMath.hpp"

namespace GOTHIC_NAMESPACE {
  inline const char*  LV_RETICLE   = "LVL_RETICLE.TGA";
  inline float        gRodLenCm    = 300.0f;   // długość wysuniętej łaty [cm]: 300, 400 albo 500 (menu niwelacji)
  inline const float  LV_ROD_HALF  = 5.0f;     // pionowa kreska musi leżeć na łacie (pół szerokości 6 cm, z zapasem) [cm]
  inline const float  LV_MAX_DIST  = 6000.0f;  // maks. celowa [cm]
  inline const float  LV_ZOOM      = 20.0f;    // powiększenie lunety (domyślne; PgUp/PgDn zmieniają gZoom w granicach LV_ZOOM_MIN..MAX)
  inline const float  LV_ZOOM_MIN  = 3.0f, LV_ZOOM_MAX = 40.0f, LV_ZOOM_STEP = 1.25f;
  inline const float  LV_TURN_FAST = 12.0f;    // obrót niwelatora [stopnie/s]
  inline const float  LV_TURN_SLOW = 1.0f;     // obrót powolny (Shift) [stopnie/s]
  inline const float  LV_STADIA_K  = 100.0f;   // stała dalmierza nitkowego (kreski na krzyżu są tylko wizualne; odczyt liczy robota)
  inline const float  LV_TURN_AUTO = 300.0f;   // obrót na łatę [stopnie/s]: 180 stopni w ok. 0,6 s

  struct RodTarget { int pointId; zVEC3 foot; const char* role; };   // role: "wstecz", "wprzod" lub "wstecz/wprzod"
  struct ScopeCallbacks {
    std::function<std::vector<RodTarget>()> targets;                           // łaty do wyboru pod pionową kreską
    std::function<bool( bool fore, zVEC3& foot )> rodFoot;                     // stopa łaty wprzód/wstecz; false = brak takiej łaty
    std::function<bool( int pointId, int midMm )> onReading;                   // false = odczyt odrzucony
    std::function<std::string()> levelState;                                   // "poziomo" / "NIEWYPOZIOMOWANY" / "" (brak poziomowania): wskaznik w lunecie
    std::function<std::string()> block;                                        // niepusty komunikat = odczyt zablokowany (niewypoziomowany niwelator)
    std::function<void()> onEnter, onLeave;                                    // np. ukrycie niwelatora, obrót łat
    std::function<bool()> undo;                                                // Backspace w lunecie: cofnij ostatni odczyt (false = nie ma czego)
  };

  inline bool      gScopeOn = false, gEntry = false, gTurning = false, gFovSaved = false, gHairsDone = false;
  inline float     gAz = 0, gFovX = 0, gFovY = 0;      // azymut osi lunety [rad]: kierunek (sin az, 0, cos az)
  inline DWORD     gLastTick = 0;
  inline bool      gLevelingOn = true;                 // poziomowanie instrumentow (libella); wylaczalne w menu glownym
  inline float     gZoom = LV_ZOOM;                    // bieżące powiększenie lunety (wspólne dla niwelatora i tachimetru)
  inline float     gTurnTo = 0;                        // docelowy azymut obrotu na łatę [rad]
  inline zVEC3     gInstrGround;
  inline zCView   *gReticle = nullptr, *gHairU = nullptr, *gHairL = nullptr, *gEntryPanel = nullptr;
  inline ScopeCallbacks gCb;
  inline int       gEntryPoint = -1, gEntryLen = 0, gEntryMm = 0;
  inline zCView*   gHintPanel = nullptr;               // lewy górny róg: klawisze Z/X i łata pod pionową kreską
  inline std::string gHintText, gEntryRole;

  inline bool ScopeActive() { return gScopeOn; }

  // Pasek skrotow na dole widoku (luneta, tachimetr): jeden wiersz, odswiezany tylko przy zmianie tekstu.
  inline zCView* gKeyBar = nullptr;
  inline std::string gKeyBarText;
  inline void KeyBarShow( const std::string& text ) {
    if ( gKeyBar && text == gKeyBarText ) return;
    PanelClose( gKeyBar ); gKeyBarText = text;
    gKeyBar = PanelOpen( 100, 7650, 8100, 8100 );
    gKeyBar->PrintCXY( zSTRING( text.c_str() ) );
  }
  inline void KeyBarHide() { PanelClose( gKeyBar ); gKeyBarText.clear(); }

  // Zblizenie lunety zmienia tylko FOV, a silnik dobiera poziom mipmap wg odleglosci: odwracamy to ujemnym biasem LOD (log2 powiekszenia), zeby latka byla ostra.
  inline void ScopeMipBias( bool on, float zoom ) {
    if ( !zrenderer ) return;
    float b = on ? -log2f( zoom ) : 0.0f; DWORD v; memcpy( &v, &b, sizeof( v ) );
    for ( unsigned long stage = 0; stage < 2; stage++ ) zrenderer->SetTextureStageState( stage, zRND_TSS_MIPMAPLODBIAS, v );
  }

  // PgUp / PgDn: zmiana powiekszenia (x1,25 na nacisniecie); true gdy sie zmienilo.
  inline bool ZoomKeys() {
    const float old = gZoom;
    if ( zinput->KeyToggled( LV_KEY_ZOOM_IN ) )  gZoom = ( std::min )( LV_ZOOM_MAX, gZoom * LV_ZOOM_STEP );
    if ( zinput->KeyToggled( LV_KEY_ZOOM_OUT ) ) gZoom = ( std::max )( LV_ZOOM_MIN, gZoom / LV_ZOOM_STEP );
    if ( gZoom == old ) return false;
    char b[48]; sprintf( b, "Powiekszenie %.0fx", gZoom ); HudMessage( b );
    return true;
  }

  // Zbliżenie lunety; poza widokiem przywraca FOV gry.
  inline void ScopeApplyZoom() {
    zCCamera* c = zCCamera::activeCam;
    if ( !c ) return;
    if ( gScopeOn ) {
      if ( !gFovSaved ) { c->GetFOV( gFovX, gFovY ); gFovSaved = true; }
      const float rad = 3.14159265f / 180.0f;
      ScopeMipBias( true, gZoom );
      c->SetFOV( (float)( 2 * atan( tan( gFovX * rad / 2 ) / gZoom ) / rad ), (float)( 2 * atan( tan( gFovY * rad / 2 ) / gZoom ) / rad ) );
    } else if ( gFovSaved ) {
      ScopeMipBias( false, 1.0f );
      c->SetFOV( gFovX, gFovY ); gFovSaved = false;
    }
  }

  // Kreski dalmiercze: tg(kąt między nimi) = 1/k, każda leży o pół tego kąta od osi. Na ekranie (pion = 8192) odstęp od środka
  // wynosi 4096 * (1/(2k)) / tg(pionowe FOV zbliżenia / 2) = 4096 * zoom / (2k * tg(pionowe FOV gry / 2)).
  inline void ScopeOpenHairs() {
    const float rad = 3.14159265f / 180.0f;
    int off = (int)( 4096.0 * gZoom / ( 2.0 * LV_STADIA_K * tan( gFovY * rad / 2 ) ) );
    if ( off < 40 || off > 3600 ) { SvTrace( "kreski dalmiercze poza zakresem ekranu - pominiete" ); return; }
    auto hair = [&]( int y ) {
      zCView* v = new zCView( 3500, y - 6, 4700, y + 6 );
      v->InsertBack( "LVL_HAIR.TGA" );
      v->SetAlphaBlendFunc( zRND_ALPHA_FUNC_BLEND );
      screen->InsertItem( v ); ViewOpenNow( v );
      return v;
    };
    gHairU = hair( 4096 - off ); gHairL = hair( 4096 + off );
  }

  inline void ScopeLeave() {
    if ( !gScopeOn ) return;
    gScopeOn = gEntry = false;
    ScopeApplyZoom();                                // przywraca FOV
    PanelClose( gHairU ); PanelClose( gHairL ); PanelClose( gEntryPanel ); PanelClose( gHintPanel ); gHintText.clear(); gHairsDone = false; KeyBarHide();
    if ( gReticle ) { gReticle->Close(); screen->RemoveItem( gReticle ); delete gReticle; gReticle = nullptr; }
    HudClose();
    if ( player ) player->showVisual = 1;
    if ( gCb.onLeave ) gCb.onLeave();
    ogame->Unpause();
  }

  inline void ScopeEnter( const zVEC3& instrumentGround, const ScopeCallbacks& cb ) {
    zCVob* cam = ogame->GetCameraVob();
    if ( !cam || gScopeOn ) return;
    gCb = cb; gInstrGround = instrumentGround;
    zVEC3 at = cam->GetAtVectorWorld();
    gAz = atan2f( at[VX], at[VZ] );                  // zaczynamy tam, gdzie patrzył gracz
    if ( player ) player->showVisual = 0;            // kamera jest w osi lunety - nic nie przesłania widoku
    if ( gCb.onEnter ) gCb.onEnter();
    HudClose();
    gReticle = new zCView( 0, 0, 8192, 8192 );
    gReticle->InsertBack( LV_RETICLE );
    gReticle->SetAlphaBlendFunc( zRND_ALPHA_FUNC_BLEND );
    screen->InsertItem( gReticle );
    ViewOpenNow( gReticle );
    gScopeOn = true; gEntry = gTurning = false; gLastTick = GetTickCount();
    ogame->Pause();
    SvTrace( "widok lunety: wlaczony" );
  }

  // Łata pod pionową kreską krzyża (indeks w targets albo -1); fwd = odległość wzdłuż osi lunety.
  inline int ScopeRodUnderLine( const std::vector<RodTarget>& targets, double* fwdOut = nullptr ) {
    const zVEC3 dir( sinf( gAz ), 0, cosf( gAz ) );
    int best = -1; double bestLat = 1e9;
    for ( size_t i = 0; i < targets.size(); i++ ) {
      double dx = targets[i].foot[VX] - gInstrGround[VX], dz = targets[i].foot[VZ] - gInstrGround[VZ];
      double fwd = dx * dir[VX] + dz * dir[VZ], lat = fabs( dx * dir[VZ] - dz * dir[VX] );
      if ( fwd > 100.0 && fwd < LV_MAX_DIST && lat < LV_ROD_HALF && lat < bestLat ) { best = (int)i; bestLat = lat; if ( fwdOut ) *fwdOut = fwd; }
    }
    return best;
  }

  // Podpowiedź w lewym górnym rogu: skróty Z/X oraz to, na którą łatę celuje pionowa kreska (albo trwający wpis).
  inline void ScopeUpdateHint( const std::string& aim ) {
    const std::string ls = gCb.levelState ? gCb.levelState() : std::string();
    const std::string line2 = aim.empty() ? "Celujesz: brak lat" : "Celujesz: lata " + aim, line3 = ls.empty() ? "" : "Instrument: " + ls;
    if ( line2 + "|" + line3 == gHintText && gHintPanel ) return;
    gHintText = line2 + "|" + line3;
    if ( !gHintPanel ) gHintPanel = PanelOpen( 150, 150, 3900, ls.empty() ? 1050 : 1450 );
    gHintPanel->ClrPrintwin();
    const int h = ls.empty() ? 1 : 3;                                          // 3 wiersze (z instrumentem) albo 2: pozycje liczone od wysokosci panelu
    gHintPanel->PrintCX( 1800, zSTRING( LV_KEYNAME_ROD_BACK " - lata wstecz   " LV_KEYNAME_ROD_FORE " - lata wprzod" ) );
    gHintPanel->PrintCX( h == 1 ? 4300 : 3300, zSTRING( line2.c_str() ) );
    if ( !ls.empty() ) gHintPanel->PrintCX( 5500, zSTRING( line3.c_str() ) );
  }

  // Enter w widoku: łata pod pionową kreską krzyża, sprawdź celową i przejdź do wpisywania odczytów.
  inline void ScopeBeginReading() {
    zCWorld* world = ogame->GetWorld();
    std::vector<RodTarget> targets = gCb.targets ? gCb.targets() : std::vector<RodTarget>();
    double bestFwd = 0;
    int best = ScopeRodUnderLine( targets, &bestFwd );
    if ( best < 0 ) { HudMessage( "Pionowa kreska nie lezy na lacie" ); return; }
    if ( gCb.block ) { const std::string bm = gCb.block(); if ( !bm.empty() ) { HudMessage( bm.c_str() ); return; } }
    const RodTarget& r = targets[best];

    double lineY = gInstrGround[VY] + LV_INSTR_H;
    zVEC3 from( gInstrGround[VX], (float)lineY, gInstrGround[VZ] );
    zVEC3 to = zVEC3( r.foot[VX], (float)lineY, r.foot[VZ] ) - from;
    float len = to.Length();
    if ( len > 40.0f ) {   // przeszkoda na poziomej linii celowej, tuz przed lata
      to = to * ( ( len - 30.0f ) / len );
      if ( world->TraceRayNearestHit( from, to, (zCVob*)nullptr,
           zTRACERAY_VOB_IGNORE_NO_CD_DYN | zTRACERAY_VOB_IGNORE_CHARACTER | zTRACERAY_POLY_IGNORE_TRANSP ) ) {
        HudMessage( "Linia celowa zaslonieta" ); return;
      }
    }
    double ideal = LevelReading( lineY, r.foot[VY], bestFwd, 0.0, 0.0 );
    if ( ideal < 0 || ideal > gRodLenCm ) { HudMessage( "Pozioma kreska jest poza lata (nad nia lub pod nia)" ); return; }

    gEntryRole = r.role; gEntry = true; gEntryPoint = r.pointId; gEntryLen = 0; gEntryMm = 0; gTurning = false;
    HudClose();
    gEntryPanel = PanelOpen( 2000, 5500, 6200, 7500 );   // pole wpisywania na dole lunety
  }

  inline void ScopeFinishEntry( int midMm ) {
    gEntry = false; PanelClose( gEntryPanel );
    if ( !gCb.onReading || !gCb.onReading( gEntryPoint, midMm ) ) HudMessage( "Odczyt odrzucony (ta lata juz ma odczyt albo nie jest na tym stanowisku)" );
  }

  inline void ScopeTick() {
    ScopeApplyZoom();
    if ( !gScopeOn ) return;
    DWORD now = GetTickCount();
    float dt = ( now - gLastTick ) / 1000.0f; gLastTick = now;
    if ( dt > 0.1f ) dt = 0.1f;
    if ( ZoomKeys() ) { PanelClose( gHairU ); PanelClose( gHairL ); gHairsDone = false; }   // kreski dalmiercze przeliczone na nowe powiekszenie
    if ( !gHairsDone && gFovSaved ) { gHairsDone = true; ScopeOpenHairs(); }     // FOV gry znany dopiero po pierwszym zastosowaniu zbliżenia

    if ( zinput->KeyToggled( LV_KEY_SCOPE ) ) {        // klawisz lunety: anuluj wpisywanie, a gdy go nie ma - wyjdź z widoku
      if ( gEntry ) { gEntry = false; PanelClose( gEntryPanel ); } else { ScopeLeave(); return; }
    }

    if ( gEntry ) {
      static const int digitKeys[10] = { KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9 };
      for ( int d = 0; d < 10; d++ )
        if ( zinput->KeyToggled( digitKeys[d] ) && gEntryLen < 4 ) { gEntryMm = gEntryMm * 10 + d; gEntryLen++; }
      if ( zinput->KeyToggled( KEY_BACK ) && gEntryLen > 0 ) { gEntryMm /= 10; gEntryLen--; }
      if ( zinput->KeyToggled( KEY_RETURN ) ) {
        if ( gEntryLen > 0 && gEntryMm <= (int)( gRodLenCm * 10 ) ) ScopeFinishEntry( gEntryMm );
      }
      if ( gEntry && gEntryPanel ) {
        char b[96];
        sprintf( b, "Lata %s (punkt %d) - srodkowa kreska [mm]:", gEntryRole.c_str(), gEntryPoint );
        gEntryPanel->ClrPrintwin();
        gEntryPanel->PrintCX( 700, zSTRING( b ) );
        sprintf( b, "%d", gEntryMm );
        gEntryPanel->PrintCX( 3500, zSTRING( gEntryLen ? b : "_" ) );       // wpisana wartość
        gEntryPanel->PrintCX( 6300, zSTRING( "Enter - zatwierdz   " LV_KEYNAME_SCOPE " - anuluj" ) );
      }
    } else {
      const float rate = ( zinput->KeyPressed( KEY_LSHIFT ) ? LV_TURN_SLOW : LV_TURN_FAST ) * 3.14159265f / 180.0f;
      if ( zinput->KeyPressed( KEY_LEFT ) )  { gAz -= rate * dt; gTurning = false; }   // ręczny obrót przerywa automatyczny
      if ( zinput->KeyPressed( KEY_RIGHT ) ) { gAz += rate * dt; gTurning = false; }
      for ( int fore = 0; fore < 2; fore++ ) {
        if ( !zinput->KeyToggled( fore ? LV_KEY_ROD_FORE : LV_KEY_ROD_BACK ) ) continue;
        zVEC3 foot;
        if ( !gCb.rodFoot || !gCb.rodFoot( fore != 0, foot ) ) { HudMessage( fore ? "Brak lata wprzod" : "Brak lata wstecz" ); continue; }
        const double dx = foot[VX] - gInstrGround[VX], dz = foot[VZ] - gInstrGround[VZ];
        if ( dx * dx + dz * dz < 100.0 ) { HudMessage( "Lata stoi pod niwelatorem" ); continue; }
        gTurnTo = (float)atan2( dx, dz ); gTurning = true;
      }
      if ( gTurning ) {                                // po najkrótszym łuku, stałą prędkością; na końcu pionowa kreska leży na łacie
        const float pi = 3.14159265f;
        float diff = gTurnTo - gAz;
        while ( diff > pi ) diff -= 2 * pi;
        while ( diff < -pi ) diff += 2 * pi;
        const float step = LV_TURN_AUTO * pi / 180.0f * dt;
        if ( fabsf( diff ) <= step ) { gAz = gTurnTo; gTurning = false; } else gAz += diff > 0 ? step : -step;
      }
      if ( zinput->KeyToggled( KEY_RETURN ) ) ScopeBeginReading();
      if ( zinput->KeyToggled( KEY_BACK ) ) HudMessage( gCb.undo && gCb.undo() ? "Cofnieto ostatni odczyt" : "Brak odczytu do cofniecia" );
    }
    KeyBarShow( gEntry ? "0-9 wpis [mm]   Backspace kasuj   Enter zatwierdz   " LV_KEYNAME_SCOPE " anuluj"
                       : "Lewo/Prawo obrot (Shift wolno)  " LV_KEYNAME_ZOOM " zoom  " LV_KEYNAME_ROD_BACK "/" LV_KEYNAME_ROD_FORE " na lata  Enter odczyt  Backspace cofnij  " LV_KEYNAME_SCOPE " wyjscie" );

    {                                                  // podpowiedź: podczas wpisu - łata wpisywana, inaczej - łata pod pionową kreską
      std::string aim = gEntryRole;
      if ( !gEntry ) {
        std::vector<RodTarget> t = gCb.targets ? gCb.targets() : std::vector<RodTarget>();
        const int i = ScopeRodUnderLine( t );
        aim = i < 0 ? "" : t[i].role;
      }
      ScopeUpdateHint( aim );
    }

    // kamera w osi lunety, patrzy poziomo w kierunku azymutu
    zCVob* cam = ogame->GetCameraVob();
    if ( cam ) {
      cam->SetPositionWorld( zVEC3( gInstrGround[VX], gInstrGround[VY] + LV_INSTR_H, gInstrGround[VZ] ) );
      cam->SetHeadingAtWorld( zVEC3( sinf( gAz ), 0, cosf( gAz ) ) );
    }
  }
}
