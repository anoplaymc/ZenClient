// The timer of a run: timer.cpp and the real features_timer.inl. Included from world_test.cpp after nav_test.inl.
static void TimerLogic() {
    using namespace tmr;
    CHECK(tmr::Clock(0, 2) == "00:00.00" && tmr::Clock(-5, 0) == "00:00" && tmr::Clock(NAN, 1) == "00:00.0" && tmr::Clock(754.349f, 2) == "12:34.34" && tmr::Clock(59.999f, 3) == "00:59.999" && tmr::Clock(3723.45f, 1) == "1:02:03.4" && tmr::Clock(1e30f, 0).size() < 12);
    CHECK(tmr::Clock(61.5f, 0) == "01:01" && Gap(3.2f, 1) == "+3.2" && Gap(-0.5f, 2) == "–0.50" && Gap(62.33f, 1) == "+01:02.3" && Gap(NAN, 1) == "+0.0");
    for (int i = 0; i < nav::kStepCount; ++i) for (int k = 0; k < i; ++k) CHECK(strcmp(nav::kSteps[i].flag, nav::kSteps[k].flag));             // the file names a step by its flag
    Book b; tmr::Run r; r.exit = 0; r.diff = 2; r.time = 500; r.when = 1798300000; r.s = {{0, 60.5f}, {4, 220}};
    CHECK(b.Add(r)); r.time = 501; CHECK(!b.Add(r)); r.time = 499.5f; CHECK(b.Add(r) && b.best.size() == 1); r.exit = 1; r.time = 300; CHECK(b.Add(r) && b.Fastest(2)->exit == 1 && !b.Fastest(0) && b.Find(0, 2)->time == 499.5f && !b.Find(0, 1));
    Book q; CHECK(q.Parse(b.Text()) && q.best.size() == 2 && q.Text() == b.Text() && q.Find(0, 2)->At(4)->t == 220 && !q.Find(0, 2)->At(7) && q.best[0].when == 1798300000);
    CHECK(q.Parse("zentimer 1\r\nr 0 0 12 5\r\ns PlankHit 3\r\ns PlankHit 4\r\ns Nothing 4\r\ns UsedCode nan\r\nr 9 0 5 5\r\ns PlankHit 1\r\nr 1 0 -5 5\r\nr 2 0 inf 5\r\nr x\r\n\xff\xfe") && q.best.size() == 1 && q.best[0].s.size() == 1 && q.best[0].s[0].t == 3);
    CHECK(!q.Parse("мусор") && !q.Parse("") && q.best.empty() && b.Remove(0, 2) && !b.Remove(0, 2) && b.best.size() == 1);
    Watch w; CHECK(w.Step(0, false) == EV_New && !w.dirty && w.Step(5, false) == EV_None); w.Passed(3); w.Passed(3); CHECK(w.s.size() == 1 && w.s[0].t == 5 && w.Step(9, true) == EV_Done && w.Step(9, true) == EV_None && w.done); w.Passed(4); CHECK(w.s.size() == 1);
    CHECK(w.Step(0.1f, false) == EV_New && w.s.empty() && !w.done); w.Clear(); CHECK(w.Step(200, false) == EV_New && w.dirty); w.Clear(); CHECK(w.Step(200, true) == EV_New && w.done && w.Step(200, true) == EV_None); CHECK(w.Step(NAN, false) == EV_None);
}
static Obj status2, timerUi, timerText, timerPic;
static void TimerGame() {
    g_fields["TimerCurrentRun"] = 0x700; g_fields["TimerStopped"] = 0x704; g_fields["TimerUI"] = 0x708; g_fields["TimerText"] = 0x710;
    g_cfg = Config(); g_npcs.clear(); g_items.clear(); g_scene = 21; g_inGame = false; g_menuOpen = false; g_ts = 1; g_inHand = -1; pvp::on = false; g_badMove = 0;
    CHECK(g_cfg.wid[WG_Timer].on && !g_cfg.wid[WG_Map].on);
    ti::tried = false; ti::book.best.clear(); DeleteFileA((world::Dir() + "timer.txt").c_str()); U::g_prefs["Diff"] = 2; U::g_parts[Raw(&timerUi)] = {&timerText, &timerPic};
    auto T = []() -> tmr::Shared& { return tmr::g_timer; };
    auto at = [&](Obj* st, float t, bool stop) { il2::At<float>(st, 0x700) = t; il2::At<bool>(st, 0x704) = stop; };
    auto fresh = [&](Obj* st) { at(st, 0, false); il2::At<Il2CppObject*>(st, 0x708) = Raw(&timerUi); il2::At<Il2CppObject*>(st, 0x710) = Raw(&timerText); st->alive = st; g_status = st; };
    auto run = [&](Obj* st, float from, float to) { for (float t = from; t < to; t += 0.5f) { at(st, t, false); NStep(0.02f); } at(st, to, false); NStep(0.02f); };
    hero.pos = {2, g_half, 2}; body.enabled = true; il2::At<float>(&puzzles, g_fields["PlankHit"]) = 0; puzzles.alive = &puzzles; for (int i = 0; i < nav::kStepCount; ++i) if (g_fields.count(nav::kSteps[i].flag)) il2::At<int>(&puzzles, g_fields[nav::kSteps[i].flag]) = 0;
    fresh(&status_); g_inGame = true; ti::findT = 0; ti::hideT = 0; NStep(0.02f, 3); CHECK(ti::ready && T().live && !T().done && T().time == 0 && !T().hasBase && T().diff == 2);
    CHECK(!timerText.enabled && !timerPic.enabled);                                                                       // the game's own one is hidden while ours is shown
    g_cfg.tmHideGame = false; NStep(0.02f); CHECK(timerText.enabled && timerPic.enabled); g_cfg.tmHideGame = true; NStep(0.02f); CHECK(!timerText.enabled); g_cfg.wid[WG_Timer].on = false; NStep(0.02f); CHECK(timerText.enabled); g_cfg.wid[WG_Timer].on = true;
    // a run: the plank at about 20 s, out of the door at 41.25
    g_toast.clear(); NWait(30); run(&status_, 0, 20); il2::At<float>(&puzzles, g_fields["PlankHit"]) = 2; NWait(40); CHECK(T().s.size() == 1 && T().s[0].step == 0 && T().s[0].t == 20 && g_toast.empty());      // nothing is told: the helper is off
    run(&status_, 20, 41.25f); ti::exitBy = nav::EX_Door; at(&status_, 41.25f, true); NStep(0.02f); CHECK(T().done && T().record && !T().dirty && T().exit == nav::EX_Door && T().time == 41.25f && !T().hasBase && g_toast == "Первый рекорд: 00:41.25" && T().best.size() == 1);
    NStep(0.02f, 5); CHECK(T().record && T().best.size() == 1); std::string file; CHECK(ReadFileU8(world::Dir() + "timer.txt", file) && file.find("r 0 2 41.250") != std::string::npos && file.find("s PlankHit 20.000") != std::string::npos);
    // Restart Run: another object of the level, the old one is gone; a cheat: no record
    auto again = [&](Obj* st, Obj* old) { old->alive = nullptr; fresh(st); il2::At<float>(&puzzles, g_fields["PlankHit"]) = 0; ti::findT = 0; timerText.enabled = timerPic.enabled = true; NStep(0.02f, 3); };
    again(&status2, &status_); CHECK(T().live && !T().done && !T().record && T().time == 0 && T().s.empty() && T().hasBase && T().base.time == 41.25f && T().base.At(0)->t == 20 && !timerText.enabled);
    run(&status2, 0, 10); g_cfg.fly = true; NStep(0.02f); g_cfg.fly = false; CHECK(T().dirty); ti::exitBy = nav::EX_Door; at(&status2, 12, true); NStep(0.02f); CHECK(T().done && !T().record && T().hasBase && ti::book.Find(0, 2)->time == 41.25f);
    // teleport and items spoil it too, the restart cleans; a better time: a record with the difference; the exit by what is done when the game tells nothing
    again(&status_, &status2); CHECK(!T().dirty); run(&status_, 0, 2); wr::Cheat(); NStep(0.02f); CHECK(T().dirty);
    again(&status2, &status_); run(&status2, 0, 40); ti::exitBy = nav::EX_Door; at(&status2, 40, true); g_toast.clear(); NStep(0.02f); CHECK(T().record && T().base.time == 41.25f && g_toast == "Новый рекорд: 00:40.00 (–1.25)" && ti::book.best.size() == 1);
    again(&status_, &status2); g_cfg.escExit = 2; NStep(0.02f); CHECK(!T().hasBase); g_cfg.escExit = 1; NStep(0.02f); CHECK(T().hasBase && T().base.time == 40); g_cfg.escExit = 0; run(&status_, 0, 6); ti::exitBy = nav::EX_Car; at(&status_, 6, true); NStep(0.02f); CHECK(T().record && !T().hasBase && T().best.size() == 2);
    ti::Do(TA_Delete, nav::EX_Car, 2); NStep(0.02f); CHECK(T().best.size() == 1); ti::Do(TA_Clear, 0, 0); NStep(0.02f); CHECK(T().best.empty() && ReadFileU8(world::Dir() + "timer.txt", file) && file == "zentimer 1\n");
    // game modes have their own clock; the main menu
    again(&status2, &status_); pvp::on = true; NStep(0.02f); CHECK(!T().live && timerText.enabled); pvp::on = false; NStep(0.02f, 2); CHECK(T().live); g_inGame = false; NStep(0.02f); CHECK(!T().live && timerText.enabled && timerPic.enabled);
    // ---- anything in any order: no handle is lost
    srand(31); const int before = g_live;
    for (int i = 0; i < 20000; ++i) {
        Obj* st = g_status ? g_status : &status_;
        if (rand() % 100 == 0) { Obj* n = st == &status_ ? &status2 : &status_; if (rand() % 3 == 0) st->alive = nullptr; fresh(n); st = n; }
        if (rand() % 200 == 0) g_inGame = rand() % 3 != 0;
        at(st, rand() % 500 ? il2::At<float>(st, 0x700) + 0.02f : Rnd(-5, 5000), rand() % 80 ? il2::At<bool>(st, 0x704) : rand() % 2);
        if (rand() % 50 == 0) { g_cfg.wid[WG_Timer].on = rand() % 4; g_cfg.tmHideGame = rand() % 2; g_cfg.escExit = rand() % 6; pvp::on = rand() % 6 == 0; ti::exitBy = rand() % 5 - 1; g_cfg.fly = rand() % 6 == 0; U::g_prefs["Diff"] = rand() % 7 - 1; }
        if (rand() % 90 == 0) ti::Do(rand() % 40 == 0 ? TA_Clear : TA_Delete, rand() % 4, rand() % 6);
        if (rand() % 60 == 0) timerPic.alive = rand() % 3 ? &timerPic : nullptr;
        ti::Tick();
        if (ti::labels.size() > 2 || ti::book.best.size() > 28 || !(T().time >= 0)) { ++g_failed; printf("FAIL: timer step %d\n", i); break; }
    }
    ++g_checks; pvp::on = false; g_inGame = false; timerPic.alive = &timerPic; ti::Tick(); CHECK(ti::labels.empty() && std::abs(g_live - before) <= 1);
    tmr::Book back; CHECK(ReadFileU8(world::Dir() + "timer.txt", file) && back.Parse(file) && back.Text() == ti::book.Text());
}
