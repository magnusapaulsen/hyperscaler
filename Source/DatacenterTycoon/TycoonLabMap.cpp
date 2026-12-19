// The map of models in the Lab: what there is to train, what builds on what, and the companies you can be.
#include "TycoonLate.h"

namespace TyLab
{
	const TCHAR* KindName(int32 Kind)
	{
		static const TCHAR* N[Kinds] = {TEXT("Language"), TEXT("Reasoning"), TEXT("Images"), TEXT("Video"), TEXT("Audio"), TEXT("Agents"), TEXT("Multimodal"), TEXT("General"), TEXT("Special")};
		return N[FMath::Clamp(Kind, 0, Kinds - 1)];
	}

	// The map follows how these are made in real life. One language model grows in steps and the rest branch off it: image models learn
	// to read from a language model, video models start as image models, reasoning is taught on top of a finished language model.
	const TArray<FNode>& Nodes()
	{
		static const TArray<FNode> N = {
			{TEXT("t1"), TEXT("Small language model"), TEXT("7 billion parameters"), TEXT("Reads, writes and chats, and gets things wrong a lot. Everything else starts here."), Text, 250000.0, 1, 2.000e+06, 2500.0f, {nullptr}, 3.0f, 0, true},
			{TEXT("t2"), TEXT("Language model"), TEXT("70 billion parameters"), TEXT("Good enough to pay for. Opens up most of the map."), Text, 3000000.0, 8, 5.000e+07, 25000.0f, {TEXT("t1")}, 3.0f, 1, true},
			{TEXT("t3"), TEXT("Large language model"), TEXT("400 billion parameters"), TEXT("As good as the big companies had a couple of years ago."), Text, 12000000.0, 16, 2.000e+08, 80000.0f, {TEXT("t2")}, 3.0f, 2, true},
			{TEXT("t4"), TEXT("Frontier language model"), TEXT("2 trillion parameters"), TEXT("Among the best in the world at what it does."), Text, 25000000.0, 32, 5.000e+08, 180000.0f, {TEXT("t3")}, 3.0f, 3, true},
			{TEXT("t5"), TEXT("Giant language model"), TEXT("10 trillion parameters"), TEXT("As much of everything ever written as it can hold."), Text, 200000000.0, 96, 4.000e+09, 700000.0f, {TEXT("t4")}, 3.0f, 4, true},
			{TEXT("i1"), TEXT("Image model"), TEXT("3 billion parameters"), TEXT("Draws what you ask for, by cleaning up noise a little at a time."), Image, 600000.0, 2, 1.000e+07, 8000.0f, {TEXT("t1")}, 5.0f, 1, false},
			{TEXT("i2"), TEXT("Large image model"), TEXT("12 billion parameters"), TEXT("Gets hands right. Understands long descriptions, because a good language model reads them for it."), Image, 6000000.0, 12, 1.000e+08, 60000.0f, {TEXT("i1"), TEXT("t2")}, 5.0f, 2, false},
			{TEXT("v1"), TEXT("Video model"), TEXT("30 billion parameters"), TEXT("An image model that has learned to move. Every second is dozens of pictures that have to agree with each other."), Video, 15000000.0, 24, 5.000e+08, 170000.0f, {TEXT("i2")}, 5.0f, 3, false},
			{TEXT("w1"), TEXT("World model"), TEXT("100 billion parameters"), TEXT("Doesn't just film a world, it knows what happens in it when you push something."), Video, 80000000.0, 64, 2.500e+09, 450000.0f, {TEXT("v1")}, 7.0f, 4, false},
			{TEXT("a1"), TEXT("Speech model"), TEXT("2 billion parameters"), TEXT("Listens and talks, in any voice."), Audio, 400000.0, 2, 8.000e+06, 7000.0f, {TEXT("t1")}, 6.0f, 1, false},
			{TEXT("a2"), TEXT("Audio model"), TEXT("13 billion parameters"), TEXT("Hears everything, not only words: engines, laughter, a window breaking next door."), Audio, 5000000.0, 8, 8.000e+07, 45000.0f, {TEXT("a1"), TEXT("t2")}, 6.0f, 2, false},
			{TEXT("r1"), TEXT("Reasoning model"), TEXT("built on 70B"), TEXT("Thinks before it answers. A finished language model that practises on problems until it gets them right."), Think, 2000000.0, 12, 6.000e+07, 45000.0f, {TEXT("t2")}, 2.0f, 2, false},
			{TEXT("r2"), TEXT("Deep reasoning model"), TEXT("built on 2T"), TEXT("Can think about one problem for days, and proves things nobody has proved before."), Think, 20000000.0, 32, 6.000e+08, 300000.0f, {TEXT("r1"), TEXT("t4")}, 2.0f, 4, false},
			{TEXT("c1"), TEXT("Code model"), TEXT("built on 70B"), TEXT("Writes software and tests it. An agent needs that before it can use a computer on its own."), Think, 2500000.0, 10, 5.000e+07, 40000.0f, {TEXT("t2")}, 1.0f, 2, false},
			{TEXT("g1"), TEXT("Agent"), TEXT("built on 400B"), TEXT("Give it a job and it does it: plans, clicks, writes code, and comes back when it is done."), Agent, 30000000.0, 48, 1.000e+09, 350000.0f, {TEXT("r1"), TEXT("c1"), TEXT("t3")}, 1.0f, 3, false},
			{TEXT("o1"), TEXT("Multimodal model"), TEXT("one model for everything"), TEXT("Text, pictures, video and sound in one head. It has to be taught by a good model of each."), Omni, 120000000.0, 96, 3.000e+09, 650000.0f, {TEXT("t4"), TEXT("i2"), TEXT("v1"), TEXT("a2")}, 5.0f, 5, true},
			{TEXT("agi"), TEXT("General intelligence"), TEXT("AGI"), TEXT("Does anything a person can do at a desk, as well as the best of them. Built from all your best work."), Final, 1000000000.0, 200, 1.500e+10, 3000000.0f, {TEXT("t5"), TEXT("r2"), TEXT("g1"), TEXT("o1"), TEXT("w1")}, 3.0f, 6, false},
			{TEXT("asi"), TEXT("Superintelligence"), TEXT("the last model"), TEXT("Your general intelligence designs its own successor. Nobody knows what happens next."), Final, 3000000000.0, 500, 4.000e+10, 10000000.0f, {TEXT("agi")}, 3.0f, 7, false},
			{TEXT("phone"), TEXT("Phone model"), TEXT("1 billion parameters"), TEXT("Small enough to run on a phone without internet. Useful, and as far as small goes."), Side, 150000.0, 1, 1.500e+06, 1800.0f, {TEXT("t1")}, 2.0f, 1, false},
			{TEXT("trans"), TEXT("Translation model"), TEXT("8 billion parameters"), TEXT("Every language to every other language, including the ones with 400 speakers."), Side, 1000000.0, 4, 2.000e+07, 14000.0f, {TEXT("t1")}, 4.0f, 1, false},
			{TEXT("music"), TEXT("Music model"), TEXT("4 billion parameters"), TEXT("Full songs with singing. The record labels would like a word."), Side, 2000000.0, 6, 4.000e+07, 28000.0f, {TEXT("a1")}, 7.0f, 2, false},
			{TEXT("med"), TEXT("Medicine model"), TEXT("folds proteins"), TEXT("Finds new medicine by working out the shape of molecules. Hospitals pay well, and nothing else builds on it."), Side, 8000000.0, 16, 1.500e+08, 90000.0f, {TEXT("t2")}, 0.0f, 2, false},
			{TEXT("wx"), TEXT("Weather model"), TEXT("forecasts ten days"), TEXT("Reads the weather like a picture. Better than the old supercomputers and a thousand times cheaper."), Side, 3000000.0, 8, 6.000e+07, 35000.0f, {TEXT("i1")}, 4.0f, 2, false},
			{TEXT("robot"), TEXT("Robot model"), TEXT("runs arms, legs and cars"), TEXT("Has practised a million times inside your world model, and now it can fold laundry."), Side, 60000000.0, 48, 1.500e+09, 420000.0f, {TEXT("w1")}, 6.0f, 5, false},
		};
		return N;
	}

	int32 Find(const FString& Key)
	{
		return Nodes().IndexOfByPredicate([&Key](const FNode& N) { return Key == N.Key; });
	}

	bool IsEnd(int32 Node)
	{
		const FString Key = Nodes()[Node].Key;
		for (const FNode& N : Nodes()) for (const TCHAR* K : N.Needs) if (K && Key == K) return false;
		return true;
	}

	int32 FromOld(int32 Kind, int32 Size)
	{
		static const TCHAR* Was[5][4] = {{TEXT("t1"), TEXT("t2"), TEXT("t4"), TEXT("t5")}, {TEXT("r1"), TEXT("r1"), TEXT("r2"), TEXT("r2")}, {TEXT("i1"), TEXT("i1"), TEXT("i2"), TEXT("i2")},
			{TEXT("v1"), TEXT("v1"), TEXT("v1"), TEXT("v1")}, {TEXT("robot"), TEXT("robot"), TEXT("robot"), TEXT("robot")}};
		return FMath::Max(0, Find(Was[FMath::Clamp(Kind, 0, 4)][FMath::Clamp(Size, 0, 3)]));
	}

	const FData& Data(int32 Kind, int32 i)
	{
		static const FData Words[Datas] = {
			{TEXT("Web crawl"), TEXT("Nearly free, but most of the internet is junk, and the model learns the junk too."), 0.4f, 1.f, 0.85f, nullptr},
			{TEXT("Books, news and code"), TEXT("Licensed from the people who wrote it. Clean, and they charge for it."), 1.f, 1.f, 1.f, nullptr},
			{TEXT("Web and synthetic"), TEXT("A language model you already have cleans up the web and writes practice material. Costs computing instead of money."), 0.3f, 1.35f, 1.1f, TEXT("t1")}};
		static const FData Practice[Datas] = {
			{TEXT("Copy your best thinker"), TEXT("A model you already have writes out its thoughts, and this one learns from them. Fast and cheap, never quite as good."), 0.2f, 0.4f, 0.88f, TEXT("r1")},
			{TEXT("Problems with answers"), TEXT("Maths and code a computer can check by itself, so it can practise millions of times."), 1.f, 1.f, 1.f, nullptr},
			{TEXT("Problems from experts"), TEXT("Doctors, lawyers and engineers write the problems and grade the answers. Expensive, and useful for more than maths."), 3.f, 1.f, 1.15f, nullptr}};
		static const FData Pictures[Datas] = {
			{TEXT("Pictures off the web"), TEXT("With whatever text was next to them, which is often wrong."), 0.4f, 1.f, 0.85f, nullptr},
			{TEXT("A licensed photo library"), TEXT("Good pictures with proper descriptions."), 1.f, 1.f, 1.f, nullptr},
			{TEXT("Web pictures, described again"), TEXT("Your language model writes a new description for every picture. It follows instructions much better."), 0.5f, 1.2f, 1.15f, TEXT("t2")}};
		static const FData Film[Datas] = {
			{TEXT("Video off the web"), TEXT("Endless amounts of it, mostly shaky and badly lit."), 0.4f, 1.f, 0.85f, nullptr},
			{TEXT("Licensed film and TV"), TEXT("Sharp, steady and properly lit. The studios know what it is worth."), 1.f, 1.f, 1.f, nullptr},
			{TEXT("Film and game engines"), TEXT("Film for how things look, and simulated worlds for how they fall, roll and break. A lot more to get through."), 1.4f, 1.3f, 1.2f, nullptr}};
		static const FData Sound[Datas] = {
			{TEXT("Podcasts and clips"), TEXT("Cheap, and there is always someone coughing."), 0.4f, 1.f, 0.85f, nullptr},
			{TEXT("Studio recordings"), TEXT("Clean sound, with everything written down."), 1.f, 1.f, 1.f, nullptr},
			{TEXT("Described by your own model"), TEXT("Your language model reads the transcripts and writes a description of every sound."), 0.5f, 1.2f, 1.12f, TEXT("t2")}};
		static const FData Grand[Datas] = {
			{TEXT("What you already have"), TEXT("Everything your other models learned from, one more time."), 0.5f, 1.f, 0.88f, nullptr},
			{TEXT("New and licensed"), TEXT("The best of every kind, bought for this."), 1.f, 1.f, 1.f, nullptr},
			{TEXT("Taught by your own models"), TEXT("Every model you have released writes lessons for it. Slow, and it ends up better than its teachers."), 0.7f, 1.4f, 1.2f, TEXT("r1")}};
		static const FData Field[Datas] = {
			{TEXT("Public data"), TEXT("What universities and governments give away."), 0.3f, 1.f, 0.85f, nullptr},
			{TEXT("Data from the industry"), TEXT("Bought from the people who do this for a living."), 1.f, 1.f, 1.f, nullptr},
			{TEXT("Paid specialists"), TEXT("People who know the field check everything it does."), 2.5f, 1.f, 1.15f, nullptr}};
		static const FData* Of[Kinds] = {Words, Practice, Pictures, Film, Sound, Practice, Grand, Grand, Field};
		return Of[FMath::Clamp(Kind, 0, Kinds - 1)][FMath::Clamp(i, 0, Datas - 1)];
	}

	const FTheme& Theme(int32 i)
	{
		// the names are in the order of Nodes()
		static const FTheme T[Themes] = {
			{TEXT("norse"), TEXT("Nordheim"), TEXT("Norse gods and creatures"), {TEXT("Ratatosk"), TEXT("Freya"), TEXT("Tyr"), TEXT("Thor"), TEXT("Odin"), TEXT("Sif"), TEXT("Idun"), TEXT("Bifrost"), TEXT("Midgard"), TEXT("Bragi"), TEXT("Gjallarhorn"), TEXT("Huginn"), TEXT("Mimir"), TEXT("Brokk"), TEXT("Valkyrie"), TEXT("Yggdrasil"), TEXT("Allfather"), TEXT("Ragnarok"), TEXT("Nisse"), TEXT("Hermod"), TEXT("Skald"), TEXT("Eir"), TEXT("Njord"), TEXT("Sleipnir")}},
			{TEXT("greek"), TEXT("Olympus Works"), TEXT("Greek gods and heroes"), {TEXT("Pan"), TEXT("Artemis"), TEXT("Hera"), TEXT("Apollo"), TEXT("Zeus"), TEXT("Narcissus"), TEXT("Iris"), TEXT("Helios"), TEXT("Gaia"), TEXT("Echo"), TEXT("Siren"), TEXT("Metis"), TEXT("Athena"), TEXT("Hephaestus"), TEXT("Heracles"), TEXT("Pantheon"), TEXT("Prometheus"), TEXT("Chaos"), TEXT("Eros"), TEXT("Hermes"), TEXT("Orpheus"), TEXT("Asclepius"), TEXT("Aeolus"), TEXT("Talos")}},
			{TEXT("liberty"), TEXT("Liberty Intelligence"), TEXT("American presidents"), {TEXT("Coolidge"), TEXT("Kennedy"), TEXT("Roosevelt"), TEXT("Lincoln"), TEXT("Washington"), TEXT("Arthur"), TEXT("Grant"), TEXT("Reagan"), TEXT("Jefferson"), TEXT("Harding"), TEXT("Truman"), TEXT("Wilson"), TEXT("Adams"), TEXT("Garfield"), TEXT("Eisenhower"), TEXT("Rushmore"), TEXT("Commander in Chief"), TEXT("Founding Father"), TEXT("Madison"), TEXT("Van Buren"), TEXT("Clinton"), TEXT("Cleveland"), TEXT("Harrison"), TEXT("Ford")}},
			{TEXT("space"), TEXT("Outer Orbit"), TEXT("Planets, stars and spacecraft"), {TEXT("Pluto"), TEXT("Mercury"), TEXT("Mars"), TEXT("Saturn"), TEXT("Jupiter"), TEXT("Comet"), TEXT("Nebula"), TEXT("Eclipse"), TEXT("Terra"), TEXT("Pulsar"), TEXT("Quasar"), TEXT("Kepler"), TEXT("Hubble"), TEXT("Sputnik"), TEXT("Voyager"), TEXT("Milky Way"), TEXT("Supernova"), TEXT("Singularity"), TEXT("Phobos"), TEXT("Satellite"), TEXT("Lyra"), TEXT("Helix"), TEXT("Solar Wind"), TEXT("Rover")}},
			{TEXT("ocean"), TEXT("Deep Current"), TEXT("Sea animals, shrimp to kraken"), {TEXT("Shrimp"), TEXT("Herring"), TEXT("Tuna"), TEXT("Orca"), TEXT("Blue Whale"), TEXT("Clownfish"), TEXT("Cuttlefish"), TEXT("Lionfish"), TEXT("Atlantis"), TEXT("Seal"), TEXT("Dolphin"), TEXT("Octopus"), TEXT("Sea Turtle"), TEXT("Hermit Crab"), TEXT("Barracuda"), TEXT("Great Reef"), TEXT("Leviathan"), TEXT("Kraken"), TEXT("Krill"), TEXT("Parrotfish"), TEXT("Humpback"), TEXT("Starfish"), TEXT("Nautilus"), TEXT("Lobster")}},
			{TEXT("coffee"), TEXT("Third Wave"), TEXT("The coffee menu"), {TEXT("Ristretto"), TEXT("Espresso"), TEXT("Cortado"), TEXT("Cappuccino"), TEXT("Quad Shot"), TEXT("Latte"), TEXT("Latte Art"), TEXT("Frappe"), TEXT("Plantation"), TEXT("Drip"), TEXT("Percolator"), TEXT("Double Shot"), TEXT("Cold Brew"), TEXT("Grinder"), TEXT("Barista"), TEXT("House Blend"), TEXT("Black Gold"), TEXT("Infinite Refill"), TEXT("Instant"), TEXT("Flat White"), TEXT("Steam Whistle"), TEXT("Decaf"), TEXT("Iced Coffee"), TEXT("Moka")}},
			{TEXT("dino"), TEXT("Cretaceous Labs"), TEXT("Dinosaurs, small to enormous"), {TEXT("Compy"), TEXT("Raptor"), TEXT("Stegosaurus"), TEXT("T. rex"), TEXT("Argentinosaurus"), TEXT("Dilophosaurus"), TEXT("Carnotaurus"), TEXT("Spinosaurus"), TEXT("Pangaea"), TEXT("Parasaur"), TEXT("Corythosaurus"), TEXT("Troodon"), TEXT("Deinonychus"), TEXT("Ankylosaurus"), TEXT("Utahraptor"), TEXT("Cretaceous"), TEXT("Apex"), TEXT("Asteroid"), TEXT("Hatchling"), TEXT("Archaeopteryx"), TEXT("Hadrosaur"), TEXT("Amber"), TEXT("Pterodactyl"), TEXT("Triceratops")}},
			{TEXT("camelot"), TEXT("Round Table Labs"), TEXT("King Arthur and his court"), {TEXT("Page"), TEXT("Squire"), TEXT("Knight"), TEXT("Lancelot"), TEXT("Arthur"), TEXT("Tapestry"), TEXT("Guinevere"), TEXT("Joust"), TEXT("Avalon"), TEXT("Herald"), TEXT("Bell Tower"), TEXT("Nimue"), TEXT("Merlin"), TEXT("Blacksmith"), TEXT("Galahad"), TEXT("Camelot"), TEXT("Excalibur"), TEXT("Holy Grail"), TEXT("Jester"), TEXT("Envoy"), TEXT("Minstrel"), TEXT("Elaine"), TEXT("Dragon"), TEXT("Green Knight")}},
		};
		return T[FMath::Clamp(i, 0, Themes - 1)];
	}

	float Quality(double Progress)
	{
		return 1.f + (MaxQuality - 1.f) * (float)FMath::Clamp(Progress - 1.0, 0.0, 1.0);
	}
}
