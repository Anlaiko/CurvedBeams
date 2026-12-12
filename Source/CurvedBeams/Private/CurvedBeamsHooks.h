#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtrTemplates.h"

class AActor;
class AFGHologram;
class AFGBeamHologram;

/**
 * The "Curve" build mode of every beam, implemented as SML hooks on the vanilla beam hologram.
 * No new building: the curve is a series of vanilla beams (child holograms) laid along a circular arc.
 *
 * Placement:
 *  before     vanilla placement and snapping. Scroll: spin the beam on its own axis (also in the other build modes).
 *  1st click  fixes the start. Scroll: segment length.
 *  2nd click  fixes the end (vanilla placement and snapping). Scroll: angle of both ends.
 *  3rd click  builds.
 *
 * Named FCurvedBeamsHooks because Config/AccessTransformers.ini makes it a friend of AFGBeamHologram
 * (needed to read and set private members of the hologram).
 */
class FCurvedBeamsHooks
{
public:
	static void Register();

private:
	enum class ECurveStep : uint8
	{
		ChoosingStart,  // vanilla placement
		ChoosingEnd,    // start fixed, the end follows the aim
		ShapingCurve    // start and end fixed, the scroll wheel bends the curve
	};

	struct FCurveState
	{
		ECurveStep Step = ECurveStep::ChoosingStart;
		FTransform Start = FTransform::Identity;
		FVector End = FVector::ZeroVector;
		/** Whether the vanilla hologram accepted the current aim (false when aiming at the sky, out of range...). */
		bool bAimValid = false;

		/** ShapingCurve only: rotation axis of the arc, angle between start direction and chord at the 2nd click, current angle. */
		FVector Axis = FVector::UpVector;
		double BaseAngle = 0.0;
		double Angle = 0.0;

		/** Segments 1..N-1 (segment 0 is the parent hologram itself). Kept and reused between curves. */
		TArray<TWeakObjectPtr<AFGBeamHologram>> Children;
	};

	struct FSegment
	{
		FVector Location;
		FQuat Rotation;
		float Length;
	};

	/** Local axis along which a beam extends from its origin. */
	static const FVector BeamLocalAxis;

	static constexpr float MinSegmentLength = 50.f;     // 0.5 m
	static constexpr float MaxSegmentLength = 800.f;    // 8 m
	static constexpr float SegmentLengthStep = 50.f;
	static constexpr float MaxCurveLength = 50000.f;    // 500 m
	static constexpr int32 MaxSegments = 256;
	static constexpr double AngleStepDegrees = 5.0;
	static constexpr double MaxAngleDegrees = 170.0;

	/** What each player chose with the scroll wheel, kept between beams (one entry per player on a server). */
	struct FPlayerChoices
	{
		/** Segment length of curves. */
		float SegmentLength = 200.f;
		/** Before placing a beam in Curve mode: spin around its own axis. */
		double SpinDegrees = 0.0;
	};

	static TMap<TWeakObjectPtr<AActor>, FCurveState> States;
	static TMap<TWeakObjectPtr<AActor>, FPlayerChoices> Choices;

	static FPlayerChoices& GetChoices(const AFGHologram* Hologram);

	// State
	/** The game's own "Curve" build mode (conveyors), already translated; the mod's own class if it cannot be loaded. */
	static TSubclassOf<class UFGHologramBuildModeDescriptor> GetCurveModeClass();
	static bool IsCurveMode(const AFGHologram* Hologram);
	static FCurveState& GetOrAddState(AFGBeamHologram* Hologram);
	/** State of a curve past its 1st click, or null. */
	static FCurveState* FindActiveCurve(const AFGHologram* Hologram);
	static void ResetCurve(AFGHologram* Hologram);
	/** A beam placed by the vanilla code (any build mode, or a curve before its 1st click): it can spin on its own axis. */
	static bool IsSpinnable(const AFGHologram* Hologram);
	/** Spins the vanilla-placed beam around its own axis. */
	static void ApplySpin(AFGHologram* Hologram);

	// Steps
	static void StartCurve(FCurveState& State, const FTransform& Start);
	static void LockEnd(FCurveState& State);
	static void StepAngle(FCurveState& State, int32 Direction);

	// Geometry
	/** Axis to bend around when the curve is a straight line along Dir. */
	static FVector DefaultBendAxis(const FVector& Dir, const FQuat& StartRotation);
	static FTransform GetShapedStart(const FCurveState& State);
	static void ComputeSegments(const FTransform& Start, const FVector& End, float BeamSize, float SegLen, TArray<FSegment>& Out);

	// Holograms
	/** Lays every segment from the state's start (or its shaped start, when bending) to its end. */
	static void LayCurve(AFGBeamHologram* Hologram, FCurveState& State);
	static AFGBeamHologram* GetOrSpawnChild(AFGBeamHologram* Parent, FCurveState& State, int32 ChildIndex, const FVector& Location);
	static void SetSegmentActive(AFGBeamHologram* Child, bool bActive);
	static void DeactivateChildren(FCurveState& State, int32 FirstIndex);
	static void PlaceSegment(AFGBeamHologram* Beam, const FSegment& Segment);

	// Private members of AFGBeamHologram (friend access)
	static float GetBeamSize(const AFGBeamHologram* Hologram);
	static float GetBeamMaxLength(const AFGBeamHologram* Hologram);
};
