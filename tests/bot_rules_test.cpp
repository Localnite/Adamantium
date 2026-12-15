// Standalone tests for the pure bot decision rules (no game, no Wine, no DLL build).
// g++ -std=c++17 -O1 -Wall -Wextra -I"../Project Reboot 3.0" -o bot_rules_test bot_rules_test.cpp && ./bot_rules_test
#include "BotRules.h"

#include <cmath>
#include <cstdio>
#include <string>

static int Failures = 0;

static void Check(bool Ok, const std::string& Name)
{
	if (!Ok)
	{
		++Failures;
		std::printf("FAIL  %s\n", Name.c_str());
	}
}

int main()
{
	using namespace BotRules;

	// 1. only real travel renews the stall deadline
	{
		Progress P;
		Observe(P, 0, 0, 10);
		Check(StalledFor(P, 12) == 2.0, "new progress starts the clock");

		// standing still (however many path requests) must not renew it
		for (int i = 0; i < 100; ++i) Observe(P, 0, 0, 12 + i * 0.01, 30.0);
		Check(StalledFor(P, 20) == 10.0, "no movement does not renew progress");

		// walking 30u does
		Observe(P, 30, 0, 20.5, 30.0);
		Check(StalledFor(P, 21) == 0.5, "30u of real travel renews progress");
	}

	// 2. loop detection by distance travelled, not by elapsed time
	{
		std::vector<LoopPoint> Trail;
		RememberLoopPoint(Trail, 0, 0, 0);
		Check(!IsLoop(Trail, 50, 0, 100), "near the anchor before walking far is not a loop");
		Check(IsLoop(Trail, 60, 20, 700), "returning after 700u of travel is a loop");
		Check(!IsLoop(Trail, 3000, 3000, 700), "being far away after 700u is not a loop");

		for (int i = 0; i < 20; ++i) RememberLoopPoint(Trail, i, 0, i * 100.0);
		Check(Trail.size() <= 8, "trail is bounded");
	}

	// 3. build-fight height budget
	{
		Check(!HeightCapped(0, 0, 0), "level ground: free to build");
		Check(!HeightCapped(700, 0, 0), "under two storeys above: free to build");
		Check(HeightCapped(800, 0, 0), "two storeys above the enemy: capped");
		Check(HeightCapped(1700, 1000, 0), "capped relative to the enemy too");
		Check(HeightCapped(1700, 0, 300), "four storeys above the fight's start: capped");
	}

	// 4. difficulty gate is stateless and stable within a slot
	{
		Check(StableGate(7, 3, 1, 1.0), "probability 1 always passes");
		Check(!StableGate(7, 3, 1, 0.0), "probability 0 never passes");
		const bool A = StableGate(7, 3, 1, 0.5);
		Check(A == StableGate(7, 3, 1, 0.5), "same bot and slot gives the same answer");

		int Passes = 0;
		for (uint64_t I = 0; I < 1000; ++I)
			Passes += StableGate(I, 3, 1, 0.5) ? 1 : 0;
		Check(Passes > 400 && Passes < 600, "half the bots pass at 50%");
	}

	// 5. segment test for an own shot blocker
	{
		Check(SegmentNearPoint(0, 0, 1000, 0, 500, 40, 100), "wall on the firing line blocks");
		Check(!SegmentNearPoint(0, 0, 1000, 0, 500, 400, 100), "wall far off the line does not");
		Check(SegmentNearPoint(0, 0, 1000, 0, -20, 0, 100), "wall just behind the muzzle still blocks");
	}

	// 6. one bounded interest objective
	{
		Interest I;
		Check(I.Offer(100, 200, 10), "first cue is accepted");
		Check(!I.Offer(500, 600, 11), "a second cue inside the window is dropped");
		Check(I.Active(17.9) && !I.Active(18.1), "interest lasts 8 seconds");
		Check(I.Offer(500, 600, 18.1), "a new cue is accepted after expiry");
	}

	// 7. damage bearing for an unseen attacker
	{
		double X = 0, Y = 0;
		Check(!BearingFromMomentum(0, 0, 0, 0, 800, X, Y), "zero knockback has no bearing");
		Check(BearingFromMomentum(0, 0, 0, 100, 800, X, Y), "knockback +Y gives a bearing");
		Check(std::abs(X) < 1 && Y < -799, "search point is 800u opposite the knockback");
	}

	// 8. crest braking
	{
		Check(CrestInput(0, 550, 1000) == 0.0, "at the crest there is no forward input");
		Check(CrestInput(10000, 550, 1000) == 1.0, "far from the crest: full speed");
		const double Mid = CrestInput(60, 550, 1000);
		Check(Mid > 0.12 && Mid < 1.0, "near the crest: smooth braking");
	}

	// 9. ammo pickup threat filter
	{
		Check(!PickupSafeFromThreat(400, 500), "refill next to a close threat is refused");
		Check(!PickupSafeFromThreat(1000, 200), "refill behind the threat is refused");
		Check(PickupSafeFromThreat(1000, 900), "refill away from a distant threat is allowed");
	}

	// 10. storm timing margins
	{
		const double Eta = WalkETA(0, 0, 10000, 0, 3000); // 7000u to walk, ~39 s
		Check(Eta > 30 && Eta < 50, "walk ETA is derived from the circle edge");
		Check(ShouldRotate(false, 60, 10, Eta), "start walking well before the shrink");
		Check(!ShouldRotate(false, 200, 10, Eta), "no need to rotate yet");
		Check(CanCommitFight(Eta, 80, 10), "plenty of time to finish a fight");
		Check(!CanCommitFight(Eta, 40, 10), "not enough time to finish a fight");
	}

	// 11. spatial hash
	{
		SpatialIndex<int> Index;
		Index.Add(1, 0, 0);
		Index.Add(2, 1000, 0);
		Index.Add(3, 100000, 0); // a different cell far away
		Index.Add(4, 1e12, 0);   // rejected as non-finite-world
		Check(Index.Size() == 3, "out-of-world points are rejected");

		std::vector<int> Out;
		Index.Nearby(0, 0, 1500, Out);
		Check(Out.size() == 2, "only nearby cells are returned");

		Index.Nearby(100000, 0, 100, Out);
		Check(Out.size() == 1 && Out[0] == 3, "a far cell is still found");

		Index.Nearby(0, 0, -1, Out);
		Check(Out.empty(), "negative radius returns nothing");

		Index.Clear();
		Check(Index.Size() == 0, "clear empties the index");
	}

	// 12. combat strafe goal
	{
		double X = 0, Y = 0;

		// enemy 1000u away, desired range 1000 => pure sideways step
		CombatGoal(0, 0, 1000, 0, 1000, 1, X, Y);
		Check(std::abs(X) < 1 && std::abs(Y - 300) < 1, "at range the goal is a sideways step");

		// enemy far away => closes in and steps only a little
		CombatGoal(0, 0, 5000, 0, 1000, 1, X, Y);
		Check(X > 700 && X < 900 && std::abs(Y - 120) < 1, "out of range the goal advances and strafes less");

		// enemy too close => backs off, clamped to 350
		CombatGoal(0, 0, 200, 0, 1000, -1, X, Y);
		Check(X <= -300 && std::abs(Y + 300) < 1, "too close the goal backs off");
	}

	// 13. footfall generator
	{
		Footfall F;
		Check(!F.Sample(0, 0, 0, true, 550, false), "first sample seeds");
		Check(!F.Sample(1, 0, 0.1, true, 550, false), "one unit is not a step");
		bool Emitted = false;
		for (int i = 1; i <= 10; ++i) Emitted |= F.Sample(i * 20.0, 0, 0.1 * i, true, 550, false);
		Check(Emitted, "walking 200u emits a footstep");
		Check(!F.Sample(100000, 0, 5, true, 550, false), "a teleport-like jump emits nothing");
	}

	// 14. aim alignment
	{
		Check(AimAligned(0, 3, 0, 2, 8), "small offsets are aligned");
		Check(!AimAligned(0, 10, 0, 2, 8), "yaw off by 10 is not aligned");
		Check(!AimAligned(0, 3, 0, 2, 20), "body off by 20 is not aligned");
		Check(AimAligned(179, -179, 0, 0, -179), "yaw wrap is handled");
		Check(WrappedDegrees(std::numeric_limits<double>::infinity()) == 0.0, "non-finite wrap does not hang");
		Check(TrackingSpread(-40.0, 50.0) > 0.0, "negative angular speed still adds positive tracking spread");
	}

	// 15. incoming shot tube
	{
		Check(IncomingShot(0, 0, 300, 30, 1, 0), "a shot passing beside us is incoming");
		Check(!IncomingShot(0, 0, 300, 300, 1, 0), "a distant shot is not incoming");
		Check(!IncomingShot(0, 0, -300, 30, 1, 0), "a shot behind us is not incoming");
		Check(!IncomingShot(0, 0, 300, 30, 2, 0), "a non-normal direction is rejected");
	}

	// 16. arrival
	{
		Check(Reached(0, 0, 0, 50, 50, 100, 100), "inside the radius and height band");
		Check(!Reached(0, 0, 0, 50, 50, 300, 100), "too high is not arrival");
	}

	// 17. burst cadence
	{
		FireBurst B;
		double R = 0.5;
		Check(B.Update(0, false, 0.5, 1.5, 0.2, 0.4, R), "a burst starts when due");
		Check(B.Update(0.1, true, 0.5, 1.5, 0.2, 0.4, R), "held stays held");
		Check(!B.Update(1.5, true, 0.5, 1.5, 0.2, 0.4, R), "burst releases after its window");

		// Stateful Step() must enforce the off-burst cooldown instead of restarting on the same tick.
		FireBurst S;
		Check(S.Step(0.0, 0.6, 0.9, 0.2, 0.4, R), "step starts burst (0.75s)");
		Check(S.Step(0.5, 0.6, 0.9, 0.2, 0.4, R), "step holds during burst");
		Check(!S.Step(0.8, 0.6, 0.9, 0.2, 0.4, R), "step releases once burst ends");
		Check(!S.Step(0.95, 0.6, 0.9, 0.2, 0.4, R), "step stays off during cooldown (0.3s)");
		Check(S.Step(1.15, 0.6, 0.9, 0.2, 0.4, R), "step starts next burst after cooldown");
	}

	// 18. aim error
	{
		AimError E;
		E.Roll(0, 100, 0.5, 0.5, 0.5);
		const double X = E.X;
		E.Roll(0.1, 100, 0.5, 0.5, 0.5);
		Check(E.X == X, "aim error holds until re-rolled");
		E.Roll(1.0, 100, 0.5, 0.5, 0.5);
		Check(E.X == 0.0, "perfect skill has no horizontal error");
	}

	// 19. heal safety
	{
		Check(HealSafeUseTime(true, false, false, false, 100, 550, 10, 100, false) == 0, "under fire: no heal");
		Check(HealSafeUseTime(false, true, false, false, 100, 550, 10, 100, false) == 0, "enemy visible: no heal");
		const double W = HealSafeUseTime(false, false, false, true, 2000, 550, 10, 100, true);
		Check(W > 0 && W <= 6.0, "long item in cover gets a bounded window");
		Check(HealCancelled(100, 0, false, false, false, 100, 2, 1000, 550, 2.5), "moving cancels a heal");
		Check(!HealCancelled(0, 0, false, false, false, 100, 2, 1000, 550, 2.5), "safe heal continues");
	}

	// 20. loot scoring
	{
		Check(WeaponScore(true, 90, 3, true, true, 1) > WeaponScore(false, 90, 3, true, true, 1), "usable gun dominates");
		Check(WeaponScore(true, 90, 3, true, true, 1) > WeaponScore(true, 90, 3, true, false, 1), "followup bonus");
		Check(LootCost(1000, 400, 0.45) < LootCost(1000, 400, 1.2), "needed item is cheaper");
	}

	// 21. storm policy
	{
		Check(!SafeDestination(0, 0, 5000, 0, 0, 0, 1000), "cannot move from safe ring into storm");
		Check(SafeDestination(2000, 0, 1000, 0, 0, 0, 1000), "moving toward the ring is allowed");
		Check(AvoidStormReentry(1200, 900, 1000), "staying inside is allowed");
		Check(!AvoidStormReentry(900, 1200, 1000), "re-entering the storm is refused");
		Check(ZoneWaypointDistance(0, 0, 10000, 0, 3000) <= 1200, "waypoint step is bounded");
	}

	// 22. landing math
	{
		const double T = BusDepartureTime(10, 0, 0, 3000, 0, 300, 0, 10, 20);
		Check(T > 19 && T < 21, "bus jump time is projected from velocity");
		Check(ReachableFromRoute(500, 0, 0, 0, 1000, 0, 100), "a point on the route is reachable");
		Check(!ReachableFromRoute(500, 2000, 0, 0, 1000, 0, 100), "a point far off the route is not");
	}

	// 23. damage pressure
	{
		DamagePressure P;
		Check(!P.Active(0), "no pressure initially");
		P.Add(1, 20, 100);
		Check(!P.Active(2), "one hit is not pressure");
		P.Add(2, 20, 100);
		Check(P.Active(3), "two hits in 4s create pressure");
		P.Reset();
		Check(!P.Active(3), "reset clears pressure");
	}

	// 24. squad allocator
	{
		int Next = 3, HumanTeam = 0, BotTeam = 0, Humans = 0, Bots = 0;
		Check(PickTeam(false, 2, Next, HumanTeam, BotTeam, Humans, Bots) == 3, "first human team");
		Check(PickTeam(false, 2, Next, HumanTeam, BotTeam, Humans, Bots) == 3, "second human joins the same team");
		Check(PickTeam(true, 2, Next, HumanTeam, BotTeam, Humans, Bots) == 4, "bot starts a different team");
		Check(PickTeam(true, 2, Next, HumanTeam, BotTeam, Humans, Bots) == 4, "second bot joins the bot team");
		Check(PickTeam(false, 2, Next, HumanTeam, BotTeam, Humans, Bots) == 5, "another human starts a new team");
	}

	// 25. posture / crouch rhythm and pickup wait
	{
		CrouchRhythm P;
		P.Request(CrouchMode::Healing, 0, 12, 0.3);
		Check(P.Sample(0.1, 0.3, true), "healing crouches immediately");
		Check(!P.Sample(0.1, 0.3, false), "recent damage stands the bot up");
		Check(P.Sample(0.4, 0.3, true), "healing toggles back after one tempo");
		Check(!P.Sample(0.65, 0.3, true), "and pulses down again on the off-beat");
		P.Request(CrouchMode::Harvest, 1, 6, 0.3);
		Check(P.Sample(3.0, 0.3, true), "harvest holds a steady crouch");
		P.Clear();
		Check(!P.Sample(3.1, 0.3, true), "clear stands up");
		Check(PickupWait(0.4, 0.1), "pickup claim holds the bot still");
		Check(!PickupWait(1.6, 0.1), "pickup hold expires");
	}

	// 26. POI population density: the headline towns outrank every other sublevel
	{
		const double Tilted = PoiPopWeight("Lab_001_e4693692", 12, 33900, -59000);
		const double Lake = PoiPopWeight("Lake_003c_a4e9cb20", 5, 63800, -43500);
		const double Dusty = PoiPopWeight("Diner_001", 7, 34700, -1800);
		const double Salty = PoiPopWeight("City_001", 4, 3000, -8600);
		const double Retail = PoiPopWeight("GenericPlot_DCE_001", 32, 24500, 37000);
		const double Road = PoiPopWeight("Road", 10, 120000, 100000);

		const double TiltedTier = PoiPopTier("Lab_001_e4693692", 12, 33900, -59000);
		const double LakeTier = PoiPopTier("Lake_003c_a4e9cb20", 5, 63800, -43500);
		const double DustyTier = PoiPopTier("Diner_001", 7, 34700, -1800);
		const double SaltyTier = PoiPopTier("City_001", 4, 3000, -8600);
		const double RetailTier = PoiPopTier("GenericPlot_DCE_001", 32, 24500, 37000);

		Check(TiltedTier > LakeTier && TiltedTier > DustyTier && TiltedTier > SaltyTier, "Tilted is the most populated POI");
		Check(LakeTier > RetailTier && DustyTier > RetailTier && SaltyTier > RetailTier, "the headline towns outrank Retail Row");
		Check(RetailTier > PoiPopTier("Road", 30, 120000, 100000), "Retail Row outranks an unnamed chest cluster");
		Check(Tilted > Retail && Retail > Road && Lake > Road && Dusty > Road && Salty > Road,
			"every headline town still draws more than a road");
		Check(PoiPopWeight("CommercialDowntown", 30, 0, 0) > 0.0
			&& PoiPopWeight("LootLake", 10, 0, 0) > 0.0, "descriptive sublevel names still work");
		Check(PoiPopWeight("TiltedTowers", 5, 0, 0) < PoiPopWeight("TiltedTowers", 25, 0, 0), "chests nudge a POI inside its tier");

		// a share of the lobby always drops away from the bus line
		int OffRouteBots = 0;

		for (int i = 0; i < 1000; ++i)
			OffRouteBots += ShouldDropOffRoute((double)(i % 1000) / 1000.0) ? 1 : 0;

		Check(OffRouteBots == 250, "a quarter of drops go off the bus route");
	}

	// 27. self-made box: get out promptly, but hold a moment when still shooting
	{
		Check(!ShouldBreakOut(0.2, false, false, false), "do not tear down a box the instant it is up");
		Check(ShouldBreakOut(2.0, false, false, false), "a quiet box is cut open after a couple of seconds");
		Check(!ShouldBreakOut(4.0, false, true, true), "a live fight gets a few seconds of cover");
		Check(ShouldBreakOut(7.0, false, true, true), "but not for the whole fight");
		Check(ShouldBreakOut(0.6, true, true, true), "storm forces an immediate exit");
	}

	// 28. fight commitment survives a brief loss of sight
	{
		Check(KeepFight(10, 3, 30, true), "briefly hidden human keeps the fight");
		Check(!KeepFight(20, 9, 30, false), "bot that has not seen a bot for a while may let go");
		Check(KeepFight(3, 6, 1, false), "freshly hurt bot holds its nerve");
		Check(KeepFight(14, 8, 30, true) && !KeepFight(14, 8, 30, false), "human contact holds longer than bot contact");
	}

	// 18b. even the best bot misses, and a target on the move is harder to hit than one standing still
	{
		// chance that a shot lands within a body's width (42 either side) and height (about 82 either side) at this range
		auto HitChance = [](double Spread, double Range)
		{
			const double Deg = 180.0 / 3.14159265358979;
			auto Within = [](double Limit, double Sigma) { return std::erf(Limit / (Sigma * std::sqrt(2.0))); };
			return Within(std::atan2(42.0, Range) * Deg, Spread) * Within(std::atan2(82.0, Range) * Deg, Spread * 0.8);
		};

		auto Strafing = [&](double Skill, double Range) // 400 units a second straight across
		{
			return HitChance(CombinedSpread(AimSpread(Skill), TrackingSpread(400.0 / Range * 57.2958, Skill)), Range);
		};

		for (double Skill = 0.0; Skill < 100.0; Skill += 10.0)
		{
			Check(AimSpread(Skill + 10.0) <= AimSpread(Skill), "more skill never aims worse");
			Check(AimDelay(Skill + 10.0) < AimDelay(Skill), "more skill reacts to movement sooner");
			Check(Strafing(Skill, 1000.0) < HitChance(AimSpread(Skill), 1000.0), "a strafing target is harder to hit");
		}

		Check(AimDelay(100.0) > 0.1, "nobody aims at the live position");
		Check(HitChance(AimSpread(100.0), 1000.0) < 0.75, "the best bot misses a still target at 1000");
		Check(Strafing(100.0, 1000.0) < 0.62, "the best bot misses a strafing target at 1000 a lot");
		Check(Strafing(35.0, 1000.0) < 0.35, "an average bot mostly misses a strafing target at 1000");
		Check(Strafing(35.0, 1000.0) > 0.08, "an average bot is still a threat");
		Check(TrackingSpread(1000.0, 50.0) == 8.0, "tracking error is capped");

		for (double Skill : { 15.0, 35.0, 60.0, 90.0 })
			std::printf("aim: skill %2.0f  500u still %2.0f%% strafing %2.0f%%   1000u still %2.0f%% strafing %2.0f%%   2000u strafing %2.0f%%\n", Skill,
				100 * HitChance(AimSpread(Skill), 500), 100 * Strafing(Skill, 500), 100 * HitChance(AimSpread(Skill), 1000), 100 * Strafing(Skill, 1000), 100 * Strafing(Skill, 2000));

		// the same for the old spread, for comparison
		for (double Skill : { 15.0, 35.0, 60.0, 90.0 })
			std::printf("old: skill %2.0f  500u %2.0f%%   1000u %2.0f%%\n", Skill, 100 * HitChance((std::fmax)(0.4, 12.0 * std::exp(-Skill / 30.0)), 500), 100 * HitChance((std::fmax)(0.4, 12.0 * std::exp(-Skill / 30.0)), 1000));
	}

	// 29. sight: the view field and how quickly a bot notices, shipped values (SightTuning defaults)
	{
		const SightTuning T;

		Check(ViewField(0, false, 2000, false, T) == 1.0, "sight: dead ahead is full strength");
		Check(ViewField(100, false, 2000, false, T) == 1.0, "sight: 100 degrees off is still full (normal view)");
		Check(std::fabs(ViewField(180, false, 2000, false, T) - 0.25) < 1e-9, "sight: directly behind, far away, normal view, is the 0.25 floor");
		Check(std::fabs(ViewField(180, true, 2000, false, T) - 0.45) < 1e-9, "sight: directly behind, far away, alert view, is 0.45");

		// monotone: turning further away never sees better
		bool Monotone = true;
		for (double Off = 0; Off < 180; Off += 2)
			if (ViewField(Off + 2, false, 2000, false, T) > ViewField(Off, false, 2000, false, T) + 1e-12) Monotone = false;
		Check(Monotone, "sight: field never grows with angle (normal)");

		// the close floors: somebody a body-length behind is seen at least at 0.6, and at 0.9 when in plain sight of the eyes
		Check(ViewField(180, false, 300, false, T) >= 0.6 - 1e-12, "sight: 3 m directly behind is at least 0.6");
		Check(ViewField(180, false, 300, true, T) >= 0.9 - 1e-12, "sight: 3 m behind and visible to the eyes is at least 0.9");
		Check(ViewField(180, false, 1200, false, T) >= 0.25 - 1e-12 && ViewField(180, false, 1200, false, T) < 0.3, "sight: 12 m directly behind is only the behind/peripheral floor");

		// no sight at all, no notice
		Check(SecondsToNotice(300, 0, false, 0.0, 1.0, 1.0, false, T) >= 30.0, "sight: a target that is never visible is never noticed");

		// the shipped behaviour the user asked for: a player right behind is noticed in a few seconds, not never
		const double Behind3m = SecondsToNotice(300, 180, false, 1.0, 1.0, 1.0, false, T);
		const double Behind10m = SecondsToNotice(1000, 180, false, 1.0, 1.0, 1.0, false, T);
		std::printf("sight: notice time, visible and normal alertness: 3 m behind %.2fs, 10 m behind %.2fs\n", Behind3m, Behind10m);
		Check(Behind3m < 3.0, "sight: 3 m behind is noticed in under 3 s");
		Check(Behind10m < 15.0, "sight: 10 m behind is noticed in under 15 s");

		// a sharp bot (alertness 1.9) in alert, 5 m away, dead ahead, is noticed well inside a second
		Check(SecondsToNotice(500, 0, true, 1.0, 1.0, 1.9, false, T) < 1.0, "sight: a sharp alert bot notices 5 m ahead within a second");
	}

	// 30. pickaxe duel spacing, reading, baiting & punishing
	{
		const double R = 296.0;
		const auto Dodge = PickaxeDuelStep(230.0, R, 70.0, true, 0.08, false, 1.0);
		Check(Dodge.Forward < 0.0 && !Dodge.bSwing && Dodge.bJump, "skilled bot dodges back and hops when opponent starts swinging");

		const auto Punish = PickaxeDuelStep(270.0, R, 70.0, true, 0.35, false, 1.0);
		Check(Punish.Forward > 0.0 && Punish.bSwing, "bot steps in and punishes during opponent swing recovery");

		const auto Cooldown = PickaxeDuelStep(220.0, R, 50.0, false, 2.0, false, -1.0);
		Check(Cooldown.Forward < 0.0 && Cooldown.Strafe < 0.0 && !Cooldown.bSwing, "bot back-pedals and circle-strafes while swing is on cooldown");

		const auto Bait = PickaxeDuelStep(280.0, R, 60.0, true, 2.0, true, 1.0);
		Check(Bait.Forward < 0.0 && !Bait.bSwing, "skilled bot pulls back during bait phase to draw a whiff");

		const auto Strike = PickaxeDuelStep(260.0, R, 60.0, true, 2.0, false, 1.0);
		Check(Strike.bSwing && std::fabs(Strike.Strafe) > 0.5, "bot swings at outer reach while circle-strafing");
	}

	// 31. where the lobby drops
	{
		int PlaceCount = 0;
		const Place* List = Places(PlaceCount);

		for (double Roll : { 0.0, 0.5, 1.0 })
		{
			const auto Shares = PlaceShares(Roll, {});
			std::vector<int> Counts;
			unsigned Seed = 7;

			for (int i = 0; i < 99; ++i)
				PickPlace(Shares, Counts, [&]() { Seed = Seed * 1103515245u + 12345u; return (Seed >> 16 & 0x7fff) / 32768.0; });

			int Least2 = 99, Most3 = 0, Total = 0;

			for (int i = 0; i < (int)Counts.size(); ++i)
				Total += Counts[i];

			for (int i = 0; i < PlaceCount; ++i)
			{
				if (List[i].Tier == 2) Least2 = (std::min)(Least2, Counts[i]);
				if (List[i].Tier == 3) Most3 = (std::max)(Most3, Counts[i]);
			}

			std::printf("drop: Tilted %d, popular towns at least %d, other places at most %d, elsewhere %d\n", Counts[0], Least2, Most3, Counts[PlaceCount]);
			Check(Total == 99 && Counts[0] >= 17 && Counts[0] <= 30, "Tilted gets 17-30 of 99");
			Check(Least2 > Most3, "every popular town gets more than any other place");
			Check(Least2 >= 6 && Most3 <= 4, "popular towns about 7, the rest a few");
		}
	}

	// 32. chests grouped into buildings, and who goes into a taken one
	{
		const std::vector<SpotXYZ> Points = { { 0, 0, 0 }, { 500, 300, 400 }, { 4000, 0, 0 }, { 4300, -200, 0 }, { 200, -100, 3000 } };
		const auto Keys = GroupBuildings(Points);
		Check(Keys[0] == Keys[1], "building: chests a floor apart in one house share it");
		Check(Keys[2] == Keys[3] && Keys[2] != Keys[0], "building: the house 40 m away is another");
		Check(Keys[4] != Keys[0], "building: something 30 m straight up is not the same house");
		const auto Reversed = GroupBuildings({ Points[4], Points[3], Points[2], Points[1], Points[0] });
		Check(Reversed[4] == Keys[0] && Reversed[1] == Keys[3], "building: the order of the chests does not matter");

		int Joins = 0;

		for (int i = 0; i < 4000; ++i)
			Joins += JoinsTakenBuilding(0x10000ull + i * 64, Keys[0]) ? 1 : 0;

		std::printf("building: %d of 4000 bots join one that is taken\n", Joins);
		Check(Joins > 700 && Joins < 1300, "building: about a quarter join");
	}

	// 33. fighting to the loadout
	{
		const Loadout Full{ true, true, false, false }, NoClose{ false, true, false, false }, SniperOnly{ false, false, false, true },
			CloseOnly{ true, false, true, false };

		Check(PreferredRange(NoClose, false, false, 3500, false, 200) >= 1400, "loadout: a rifle alone keeps them away");
		Check(PreferredRange(Full, false, false, 3500, false, 200) <= 1000, "loadout: with a shotgun to fall back on the rifle comes closer");
		Check(PreferredRange(SniperOnly, false, true, 5000, false, 200) >= 2500, "loadout: a sniper alone stays far off");
		Check(PreferredRange(CloseOnly, false, false, 2500, false, 200) < PreferredRange(Full, false, false, 2500, false, 200), "loadout: an SMG without a rifle closes in");
		Check(PreferredRange(Full, false, false, 3500, false, 40) > PreferredRange(Full, false, false, 3500, false, 200), "loadout: badly hurt gives ground");
		Check(PreferredRange(Full, true, false, 1300, true, 200) < PreferredRange(Full, true, false, 1300, false, 200), "loadout: a shotgun push closes right in");
		Check(PushFactor(Full, 200, 300) > 1.0 && PushFactor(NoClose, 200, 300) < 0.3, "loadout: push with a shotgun, not without a close gun");
		Check(PushFactor(Full, 40, 300) < PushFactor(Full, 200, 300) && PushFactor(Full, 200, 20) < PushFactor(Full, 200, 300), "loadout: hurt or short of materials pushes less");
	}

	if (Failures == 0)
		std::printf("bot_rules_test: all checks passed\n");
	return Failures != 0;
}
