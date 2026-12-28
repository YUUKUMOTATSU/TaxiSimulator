#pragma once
#include "CoreMinimal.h"
#include "ExamDesk.h"
#include "Sim/Boarding.h"
#include "Sim/Buttons.h"
#include "Sim/Controls.h"
#include "Sim/Crossing.h"
#include "Sim/Coach.h"
#include "Sim/Dash.h"
#include "Sim/Fleet.h"
#include "Sim/Gauges.h"
#include "Sim/Pupil.h"
#include "TaxiPawn.h"
#include "ExamPawn.generated.h"

class AExamYard;
class UExamVoice;
class USchoolCar;

/** The driving school's car, driven the way the school wants it: selector and handbrake by hand, creeping against the brake, every wheel watched. */
UCLASS()
class AExamPawn : public ATaxiPawn
{
	GENERATED_BODY()
public:
	virtual void BeginPlay() override;
	virtual void Tick(float Dt) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	struct FNote { FString Text; int32 Level = 0; double At = 0; };          // 0 plain, 1 touched, 2 went up
	const sim::Gauges& GetGauges() const { return Gauges; }
	const TArray<FNote>& GetNotes() const { return Notes; }
	AExamYard* GetYard() const { return Yard; }
	const UExamVoice* GetVoice() const { return Voice; }
	bool IsHandBrakeOn() const { return bHand; }
	bool IsTopView() const { return bTop; }
	double GetThrottle() const { return Pedals.Throttle; }
	double GetBrake() const { return Pedals.Brake; }
	int32 GetSpot() const { return Spot; }
	static const TCHAR* WheelName(int32 I);

	void GoTo(int32 Index);
	void NameSpot(int32 Index) { Spot = Index; }                              // only the caption
	/** Parked: P, handbrake on, nothing remembered. */
	void Park(double X, double Y, double Yaw);
	void SelectGear(sim::Gear G);
	void IgnorePad() { bNoPad = true; Holds = sim::Buttons::Set::PlayStation; }
	void SetHandBrake(bool bOn);
	void SetBlinker(int32 Side);                                              // 1 left, -1 right, 0 off
	void SetHazard(bool bOn) { bHazard = bOn; }
	void SetBelt(bool bOn);
	void SetWindow(bool bDown);
	void PushStart();                                                         // the start button
	void Look(double Yaw, double Pitch) { LookYaw = Yaw; LookPitch = Pitch; } // degrees, right and up positive
	const sim::Dash& GetDash() const { return Dash; }
	const FExamDesk& GetDesk() const { return Desk; }
	FExamDesk& GetDesk() { return Desk; }
	const sim::Neck& GetNeck() const { return Neck; }
	bool IsSheetShown() const { return bSheet; }
	void ShowSheet(bool bOn) { bSheet = bOn; }
	/** A whole mock test, on foot in front of the parked car, or practice again. */
	void SetTest(bool bOn);
	/** Getting in and out, seat and mirrors. */
	const sim::Boarding& GetBoard() const { return Board; }
	sim::Boarding& GetBoard() { return Board; }
	bool IsOnFoot() const { return Board.OnFoot(); }
	/** What the button for doors does now; empty when nothing. */
	FString Prompt() const;
	/** A text with the names of the buttons in it, as they are on what the player holds: "{brake}", see Sim/Buttons.h. */
	FString Named(const FString& Text) const { return Text.Contains(TEXT("{")) ? FString(UTF8_TO_TCHAR(sim::Buttons::Fill(TCHAR_TO_UTF8(*Text), Holds).c_str())) : Text; }
	sim::Buttons::Set GetHolds() const { return Holds; }
	void Hold(sim::Buttons::Set What) { Holds = What; }

	/** The menu of the menu button in a test, and of a test that is over. */
	enum class EAsk : uint8 { None, Pause, Stopped, Over };
	enum class EChoice : uint8 { GoOn, Words, GiveUp, Again, Sheet, Restart, Practice, Film, Quiz };
	EAsk GetAsk() const { return Ask; }
	const TArray<EChoice>& GetChoices() const { return Choices; }
	int32 GetChosen() const { return Chosen; }
	FString NameOf(EChoice C) const;
	int32 SubtitlesNow() const { return Subtitles; }
	int32 GetSheetAt() const { return SheetAt; }                              // the chosen line: first those that cost points, then the advice
	static constexpr int32 SheetRows = 14;                                    // lines of the sheet on the screen

	/** The menus of practice: rows to choose from. Id says what happens: "item:left", "page:book", "tips"... (Pick). */
	enum class EPage : uint8 { None, Main, Items, Book, Places, Quiz, Route, Shows, Shown };
	struct FRow { FString Text, Side, Id; bool bHead = false; };
	EPage GetPage() const { return Page; }
	const TArray<FRow>& GetRows() const { return Rows; }
	int32 GetRow() const { return Row; }
	bool IsForTips() const { return bForTips; }                               // the page with the map: for the route with cards, not for a test
	void OpenPage(EPage To);
	/** Does what this row says, as the button does. False when it is not on the page. */
	bool Pick(const FString& Id);
	/** One item from its entrance, with what to do next. */
	void Practise(const sim::Item& What);
	/** The whole route with a card for each part; mistakes are shown at once and nothing stops it. */
	void WalkThrough();
	/** The same once more: the item from its entrance, or this place of the course. */
	void OnceMore();
	/** The coach drives this item, or one of the routes, and says before everything he does what it is (ExamCoach.cpp). */
	bool Show(const FString& Id);
	bool ShowRoute(int32 Way);
	/** On a route he minds the cars and people that are there now. */
	void MindOthers();
	bool IsShown() const { return Coach.Is(); }
	bool IsShowOver() const { return bShowOver; }
	bool IsShowStopped() const { return bShowStop; }
	bool IsShowSlow() const { return bShowSlow; }
	double GetShowRate() const { return ShowRate; }
	const sim::Coach& GetCoach() const { return Coach; }
	/** The file of the voice that says this. */
	static FString CoachKey(const std::string& Say);
	const std::vector<sim::Quiz::Asked>& GetAsked() const { return Asked; }
	int32 GetAskedAt() const { return AskedAt; }

	/** A drive looked at again: all mistakes on the course from above, and the seconds around each. */
	struct FFilm
	{
		enum class EView : uint8 { Map, Above, Seat, Behind };
		enum class EBack : uint8 { Sheet, Stopped, Book, None };
		sim::Replay R;
		bool bOn = false, bPlay = false;
		EView View = EView::Map, Last = EView::Above;
		EBack Back = EBack::None;
		int32 At = 0;                                                         // the mistake
		double T = 0, Slow = 1, Yaw = 0;                                      // seconds of the drive; which way is up from above
		const sim::Miss* Miss() const { return R.Misses.size() > (size_t)At ? &R.Misses[(size_t)At] : nullptr; }
	};
	const FFilm& GetFilm() const { return Film; }
	bool OpenFilm(sim::Replay&& R, int32 Line, bool bPlay, FFilm::EBack Back);
	void PlayFilm(int32 Line);
	void CloseFilm();
	/** A whole test that is driven by the checks from here: the learner sits already. */
	void LeadCheck(const sim::Lesson& L, double X, double Y, double Yaw, bool bTips = false);
	/** Answers the menu, as the button does. */
	bool Answer(EChoice C) { if (!Choices.Contains(C)) return false; Choose(C); return true; }
	void Misfit(bool bOn) { bMisfit = bOn; }
	/** As a lesson of the checks begins: parked there, engine and belt as it says. */
	void Ready(const sim::Lesson& L, double X, double Y, double Yaw);
	/** A lever, switch or door touched by the learner of the checks. Unlike a player's hand it can do what the car's locks forbid. */
	void Touch(const sim::Act& A);
	const USchoolCar* GetSchoolCar() const { return School; }
	bool IsHazardOn() const { return bHazard; }
	/** Where a point of the course (Unreal, cm) is in one of the mirrors, for the check. */
	bool InMirror(int32 Mirror, const FVector& Point, FVector2D& At) const;
	void SetTopView(bool bOn) { bTop = bOn; bSnap = true; }
	/** Looks from a place of the course to another (metres), or with an angle of 0 through the player's eyes again; for the check. */
	void SetFreeView(const FVector& From, const FVector& To, float Angle) { FreeFrom = From; FreeTo = To; FreeAngle = Angle; bSnap = true; }
	/** These and nobody else: somebody at a certain place for a lesson of the checks, or so many cars and people. */
	void Meet(const std::vector<sim::Guest>& Guests);
	void Meet(int32 Cars, int32 People, unsigned Seed);
	bool HasOthers() const { return bOthers; }
	/** Day or night, dry or rain, from now on; the headlamps are the learner's own business. */
	void SetWeather(bool bDark, bool bWet);
	void WishWeather(bool bDark, bool bWet) { bNight = bDark; bRain = bWet; SetWeather(bDark, bWet); }      // and at every new start
	void SetLamps(bool bOn) { bLampsAuto = false; bLampsOn = bOn; }
	bool AreLampsOn() const { return bLampsShown; }
	bool AreBackLampsOn() const;
	/** What the body ran into since the car was parked. */
	const TArray<FString>& GetStruck() const { return Hits; }

	/** Drives instead of the player while it is set (AExamCheck). */
	TFunction<void(sim::CarInput&)> Script;

protected:
	virtual void BuildCar() override;
	virtual void Lamps(float Dt) override;
	virtual uint32 Read(sim::CarInput& In, float Dt) override;
	virtual void Press(uint32 Edge) override;
	virtual void Drive(const sim::CarInput& In, float Dt) override;
	virtual void Struck(const UPrimitiveComponent* What, double Lost) override;
	virtual double GroundZ(double X, double Y, double From) const override;
	virtual void Camera(float Dt) override;

private:
	enum EExamAct : uint32 { ExUp = 1u << 16, ExDown = 1u << 17, ExP = 1u << 18, ExR = 1u << 19, ExN = 1u << 20, ExD = 1u << 21, ExHand = 1u << 22, ExNext = 1u << 23, ExBack = 1u << 24, ExStart = 1u << 25, ExBelt = 1u << 26, ExHazard = 1u << 27,
		ExWindow = 1u << 28, ExMain = 1u << 29, ExSheet = 1u << 30, ExTest = 1u << 31 };
	void Note(const FString& Text, int32 Level = 0);
	void Shift(sim::Gear G);                                                  // by the driver's hand: out of P only with the foot on the brake

	void Judge(const sim::CarInput& In, float Dt);
	void OnBoard(float Dt);                                                   // one step of getting in and out
	void Company();                                                           // who else is on the course for this drive
	void Open(EAsk What);
	void Choose(EChoice C);
	void SetLock(bool bOn);
	FVector SeatShift() const;                                                // centimetres the eyes are from where they belong
	bool IsFrozen() const { return Ask == EAsk::Pause || Page != EPage::None || Film.bOn || bShowStop || (bSheet && !Desk.IsTest() && !Desk.IsOver()); }
	void PressPage(uint32 E);
	void PressShow(uint32 E);
	void StartShow(const sim::Demo& What);
	void EndShow();
	void Lead(sim::CarInput& In, float DtIn);
	void SetShowRate(double Rate);
	void TakeOver();
	double Reach() const;                                                     // from the rear axle to the bumper, m
	sim::Coach Coach;
	sim::Boarding::Input ShowIn;
	sim::Fleet::Escort ShowEyes;                                              // how he minds the others on a route
	double ShowBase = 1, ShowRate = 1, ShowYaw = 0, ShowNod = 0;              // how fast the world went before, and goes now beside that; where he looks
	bool bShowStop = false, bShowSlow = false, bShowOver = false, bShowWaits = false, bShowMinds = false;
	void PressFilm(uint32 E);
	void PressSheet(uint32 E);
	void Roll(float Dt);                                                      // the film: puts the car where it was
	bool FilmCamera(float Dt);                                                // false: the film is seen through the driver's eyes
	void Shake(float Dt);                                                     // the pad in the hands
	int32 CountLines(bool bHints) const;
	/** The car as it was before the film. */
	struct FWas { sim::Car Car; sim::Dash Dash; sim::Gauges Gauges; sim::Boarding Board; sim::Crossing Rail; sim::Sensor Slope; double Clock = 0; int32 Blinker = 0, View = 0; bool bHand = true, bHazard = false, bSticky = false, bTop = false, bNight = false, bRain = false; };
	TUniquePtr<FWas> Kept;
	FFilm Film;
	EPage Page = EPage::None;
	TArray<FRow> Rows;
	int32 Row = 0;
	bool bForTips = false;
	bool bLeaving = false;                                                    // the game is left when it is said once more
	std::vector<sim::Quiz::Asked> Asked;                                      // the questions, and which one is on
	int32 AskedAt = 0;
	bool bMenus = true;                                                       // open the menu by itself: not in the checks
	double Honk = 0; bool bHorn = false;                                      // the horn of a scripted drive, seconds; the player's
	double Buzz = 0, Hard = 0;                                                // of the small motor of the pad; seconds of hard braking
	uint64 Rumble[2] = {};

	static constexpr uint32 ExMenu = ActMeter, ExYes = ActDoor, ExPause = ActOff, ExAct = ActGear, ExLock = ActTime;      // the taxi's, which mean nothing here
	sim::Boarding Board;
	sim::Boarding::Input BoardIn;
	sim::Buttons::Set Holds = sim::Buttons::Set::Keys;                        // what was used last
	sim::Stuck Stuck;                                                         // why it does not go
	bool bHeld = false;                                                       // nothing was used yet
	uint32 Stale = 0;                                                         // held since before a menu came or went: they do nothing until they are let go
	bool bChose = false;
	double RowHeld = 0;                                                       // seconds up or down is held: it goes on by itself
	EAsk Ask = EAsk::None;
	TArray<EChoice> Choices;
	int32 Chosen = 0, SheetAt = 0, Subtitles = 2;
	double SquareHeld = 0, LookFor = 0;                                       // seconds: the button for the cabin menu; the eyes where they are
	sim::See LookAt = sim::See::Ahead;
	bool bGone = false, bSquareUsed = false;
	void Turn(double X, double Y, sim::See Key, double MouseX, double MouseY, float Dt);      // the head

	FExamDesk Desk;
	sim::Neck Neck;
	double FreeYaw = 0, FreePitch = 0;                                       // where the mouse has left it
	bool bOthers = true, bNight = false, bRain = false;                       // other cars and people, night and rain, as the player wants it
	int32 Judged = 0;                                                        // which build of the course the desk knows
	std::vector<sim::Knock> Knocks;                                          // of this frame
	double MenuHeld = 0, Traction = 0;
	bool bSheet = false, bSticky = false;                    // bSticky: the turn signal lever does not spring back
	sim::Dash Dash;
	sim::Gauges Gauges;
	sim::SteeringWheel Hands;
	sim::CarInput Pedals;                                                    // what the car got this frame, for the display
	TArray<FNote> Notes;
	TArray<FString> Hits;
	double LastHit = -9;
	FVector FreeFrom = FVector::ZeroVector, FreeTo = FVector::ZeroVector;
	float FreeAngle = 0;
	bool bHand = true, bTop = false, bBothFeet = false;
	int32 Spot = 0;
	double StandZ = 0;                                                       // height of the ground under the learner's feet
	bool bMisfit = false;                                                    // the seat is wrong, says the learner of the checks
	double Driven = 0;                                                       // metres since the start; the help goes away by itself
	UPROPERTY() TObjectPtr<AExamYard> Yard;
	UPROPERTY() TObjectPtr<USchoolCar> School;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> BackLamp;               // reversing lamps, and what they light at night
	UPROPERTY() TObjectPtr<USpotLightComponent> BackBeam;
	UPROPERTY() TObjectPtr<UExamVoice> Voice;
	bool bVoiced = false;                                                    // its files were looked for
};
