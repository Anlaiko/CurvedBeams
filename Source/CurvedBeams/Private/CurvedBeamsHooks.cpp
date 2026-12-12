#include "CurvedBeamsHooks.h"

#include "CurvedBeams.h"
#include "CurvedBeamBuildMode.h"
#include "CurvedBeamsConfig.h"
#include "CurvedBeamsHints.h"
#include "Equipment/FGBuildGun.h"
#include "Equipment/FGBuildGunBuild.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Actor.h"
#include "Hologram/FGHologram.h"
#include "Hologram/FGBuildableHologram.h"
#include "Hologram/FGBeamHologram.h"
#include "Patching/NativeHookManager.h"
#include "Hologram/FGHologramBuildModeDescriptor.h"
#include "UObject/UObjectGlobals.h"

const FVector FCurvedBeamsHooks::BeamLocalAxis = FVector::ForwardVector;
TMap<TWeakObjectPtr<AActor>, FCurvedBeamsHooks::FCurveState> FCurvedBeamsHooks::States;
TMap<TWeakObjectPtr<AActor>, FCurvedBeamsHooks::FPlayerChoices> FCurvedBeamsHooks::Choices;

namespace
{
	TWeakObjectPtr<AActor> StateKey(const AActor* Actor)
	{
		return TWeakObjectPtr<AActor>(const_cast<AActor*>(Actor));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------

TSubclassOf<UFGHologramBuildModeDescriptor> FCurvedBeamsHooks::GetCurveModeClass()
{
	static TSubclassOf<UFGHologramBuildModeDescriptor> CurveMode;
	if (!CurveMode)
	{
		static const TCHAR* VanillaCurvePath =
			TEXT("/Game/FactoryGame/Buildable/Factory/-Shared/BuildGunModes/BuildMode_Curve.BuildMode_Curve_C");
		CurveMode = LoadClass<UFGHologramBuildModeDescriptor>(nullptr, VanillaCurvePath);
		if (CurveMode)
		{
			CurveMode->AddToRoot();
		}
		else
		{
			UE_LOG(LogCurvedBeams, Warning, TEXT("Vanilla Curve build mode not found, using the mod's own"));
			CurveMode = UCurvedBeamBuildMode::StaticClass();
		}
	}
	return CurveMode;
}

bool FCurvedBeamsHooks::IsCurveMode(const AFGHologram* Hologram)
{
	return Hologram
		&& Hologram->IsA<AFGBeamHologram>()
		&& Hologram->GetParentHologram() == nullptr
		&& Hologram->IsCurrentBuildMode(GetCurveModeClass());
}

FCurvedBeamsHooks::FCurveState& FCurvedBeamsHooks::GetOrAddState(AFGBeamHologram* Hologram)
{
	// Forget holograms that no longer exist
	for (auto It = States.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
	return States.FindOrAdd(StateKey(Hologram));
}

FCurvedBeamsHooks::FCurveState* FCurvedBeamsHooks::FindActiveCurve(const AFGHologram* Hologram)
{
	if (!IsCurveMode(Hologram))
	{
		return nullptr;
	}
	FCurveState* State = States.Find(StateKey(Hologram));
	return (State && State->Step != ECurveStep::ChoosingStart) ? State : nullptr;
}

FCurvedBeamsHooks::FPlayerChoices& FCurvedBeamsHooks::GetChoices(const AFGHologram* Hologram)
{
	for (auto It = Choices.CreateIterator(); It; ++It)
	{
		if (!It->Key.IsValid())
		{
			It.RemoveCurrent();
		}
	}
	// Keyed by the player building (null key if unknown: still works, shared)
	return Choices.FindOrAdd(StateKey(Hologram ? Hologram->GetConstructionInstigator() : nullptr));
}

bool FCurvedBeamsHooks::IsSpinnable(const AFGHologram* Hologram)
{
	return Hologram
		&& IsCurveMode(Hologram)
		&& Hologram->GetParentHologram() == nullptr
		&& FindActiveCurve(Hologram) == nullptr;
}

void FCurvedBeamsHooks::ApplySpin(AFGHologram* Hologram)
{
	const double SpinDegrees = GetChoices(Hologram).SpinDegrees;
	if (SpinDegrees != 0.0)
	{
		const FQuat Spin(BeamLocalAxis, FMath::DegreesToRadians(SpinDegrees));
		Hologram->SetActorRotation(Hologram->GetActorQuat() * Spin);
	}
}

void FCurvedBeamsHooks::ResetCurve(AFGHologram* Hologram)
{
	if (FCurveState* State = States.Find(StateKey(Hologram)))
	{
		State->Step = ECurveStep::ChoosingStart;
		DeactivateChildren(*State, 0);
	}
	FCurvedBeamsHints::SetScrollHint(Hologram, ECurvedBeamsScrollHint::Vanilla);
}

// ---------------------------------------------------------------------------------------------------------------------
// Steps
// ---------------------------------------------------------------------------------------------------------------------

void FCurvedBeamsHooks::StartCurve(FCurveState& State, const FTransform& Start)
{
	State.Step = ECurveStep::ChoosingEnd;
	State.Start = Start;
	State.End = Start.GetLocation();
}

void FCurvedBeamsHooks::LockEnd(FCurveState& State)
{
	State.Step = ECurveStep::ShapingCurve;

	const FQuat StartQuat = State.Start.GetRotation();
	const FVector T = StartQuat.RotateVector(BeamLocalAxis).GetSafeNormal();
	const FVector Dn = (State.End - State.Start.GetLocation()).GetSafeNormal();
	const FVector Cross = FVector::CrossProduct(T, Dn);

	if (Dn.IsNearlyZero())
	{
		State.Axis = StartQuat.GetUpVector();
		State.BaseAngle = 0.0;
	}
	else if (Cross.Size() > 1e-3)
	{
		// Current arc: rotating T around Axis by BaseAngle gives the chord direction
		State.Axis = Cross.GetSafeNormal();
		State.BaseAngle = FMath::Acos(FMath::Clamp(FVector::DotProduct(T, Dn), -1.0, 1.0));
	}
	else
	{
		// Straight line (forward or backward): pick a bend axis
		State.Axis = DefaultBendAxis(Dn, StartQuat);
		State.BaseAngle = FVector::DotProduct(T, Dn) > 0.0 ? 0.0 : PI;
	}
	State.Angle = State.BaseAngle;
}

void FCurvedBeamsHooks::StepAngle(FCurveState& State, int32 Direction)
{
	const double StepRad = FMath::DegreesToRadians(AngleStepDegrees);
	const double MaxAngle = FMath::DegreesToRadians(MaxAngleDegrees);
	// Snap to the angle grid first, so that the steps land on round values
	const double Snapped = FMath::RoundToDouble(State.Angle / StepRad) * StepRad;
	State.Angle = FMath::Clamp(Snapped + FMath::Sign(Direction) * StepRad, -MaxAngle, MaxAngle);
}

// ---------------------------------------------------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------------------------------------------------

FVector FCurvedBeamsHooks::DefaultBendAxis(const FVector& Dir, const FQuat& StartRotation)
{
	// Perpendicular to Dir, as close as possible to world up (or to the beam's side when Dir is vertical)
	const FVector Ref = FMath::Abs(Dir.Z) < 0.9 ? FVector::UpVector : StartRotation.GetRightVector();
	return (Ref - Dir * FVector::DotProduct(Ref, Dir)).GetSafeNormal();
}

FTransform FCurvedBeamsHooks::GetShapedStart(const FCurveState& State)
{
	if (State.Step != ECurveStep::ShapingCurve)
	{
		return State.Start;
	}
	// Rotate the start direction around the arc axis: the chord stays the same, only the bend changes.
	// The end direction follows by symmetry of the circular arc.
	FTransform Shaped = State.Start;
	Shaped.SetRotation(FQuat(State.Axis, State.BaseAngle - State.Angle) * State.Start.GetRotation());
	return Shaped;
}

void FCurvedBeamsHooks::ComputeSegments(const FTransform& Start, const FVector& End, float BeamSize, float SegLen, TArray<FSegment>& Out)
{
	Out.Reset();

	const FQuat StartQuat = Start.GetRotation();
	const FVector P0 = Start.GetLocation();
	const FVector T = StartQuat.RotateVector(BeamLocalAxis).GetSafeNormal();

	FVector D = End - P0;
	double Dist = D.Size();
	if (Dist < MinSegmentLength)
	{
		// Too close: a single minimal segment along the start direction
		D = T * MinSegmentLength;
		Dist = MinSegmentLength;
	}
	const FVector Dn = D / Dist;
	const double CosPhi = FMath::Clamp(FVector::DotProduct(T, Dn), -1.0, 1.0);
	const double Phi = FMath::Acos(CosPhi); // angle between the start direction and the chord

	// Nearly straight: a line toward the end
	if (Phi < FMath::DegreesToRadians(0.5))
	{
		const double Length = FMath::Min(Dist, (double)MaxCurveLength);
		const int32 Count = FMath::Clamp(FMath::CeilToInt(Length / SegLen), 1, MaxSegments);
		const double Step = Length / Count;
		const FQuat Rot = FQuat::FindBetweenNormals(T, Dn) * StartQuat;
		for (int32 i = 0; i < Count; ++i)
		{
			Out.Add({ P0 + Dn * (Step * i), Rot, (float)Step });
		}
		return;
	}

	// Circular arc tangent to T at P0 and passing through End.
	// N: in-plane normal pointing toward the end. B: rotation axis of the arc.
	FVector N = (Dn - T * CosPhi).GetSafeNormal();
	if (N.IsNearlyZero() || CosPhi < -0.9999)
	{
		N = DefaultBendAxis(T, StartQuat); // end right behind the start
	}
	const FVector B = FVector::CrossProduct(T, N).GetSafeNormal();

	const double ClampedPhi = FMath::Min(Phi, FMath::DegreesToRadians(MaxAngleDegrees));
	const double Radius = Dist / (2.0 * FMath::Sin(ClampedPhi));
	double Theta = 2.0 * ClampedPhi; // total turning angle
	double ArcLength = Radius * Theta;
	if (ArcLength > MaxCurveLength)
	{
		ArcLength = MaxCurveLength;
		Theta = ArcLength / Radius;
	}

	const int32 Count = FMath::Clamp(FMath::CeilToInt(ArcLength / SegLen), 1, MaxSegments);
	const double Delta = Theta / Count;
	const double Chord = 2.0 * Radius * FMath::Sin(Delta * 0.5);
	// Extra length so that the outer edges of two consecutive segments meet without a gap
	const double Overlap = 0.5 * BeamSize * FMath::Tan(Delta * 0.5);

	auto PointAt = [&](double A)
	{
		return P0 + Radius * (FMath::Sin(A) * T + (1.0 - FMath::Cos(A)) * N);
	};

	for (int32 i = 0; i < Count; ++i)
	{
		const double A0 = Delta * i;
		const double A1 = Delta * (i + 1);
		const FVector C0 = PointAt(A0);
		const FVector Dir = (PointAt(A1) - C0).GetSafeNormal();
		const double Before = (i > 0) ? Overlap : 0.0;
		const double After = (i < Count - 1) ? Overlap : 0.0;

		Out.Add({ C0 - Dir * Before, FQuat(B, (A0 + A1) * 0.5) * StartQuat, (float)(Chord + Before + After) });
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Holograms
// ---------------------------------------------------------------------------------------------------------------------

void FCurvedBeamsHooks::LayCurve(AFGBeamHologram* Hologram, FCurveState& State)
{
	const float SegLen = FMath::Min(GetChoices(Hologram).SegmentLength, GetBeamMaxLength(Hologram));

	TArray<FSegment> Segments;
	ComputeSegments(GetShapedStart(State), State.End, GetBeamSize(Hologram), SegLen, Segments);
	if (Segments.Num() == 0)
	{
		return;
	}

	// Segment 0 is the hologram itself, the others are child holograms
	PlaceSegment(Hologram, Segments[0]);
	for (int32 i = 1; i < Segments.Num(); ++i)
	{
		if (AFGBeamHologram* Child = GetOrSpawnChild(Hologram, State, i - 1, Segments[i].Location))
		{
			SetSegmentActive(Child, true);
			PlaceSegment(Child, Segments[i]);
		}
	}
	DeactivateChildren(State, Segments.Num() - 1);
}

AFGBeamHologram* FCurvedBeamsHooks::GetOrSpawnChild(AFGBeamHologram* Parent, FCurveState& State, int32 ChildIndex, const FVector& Location)
{
	if (State.Children.Num() <= ChildIndex)
	{
		State.Children.SetNum(ChildIndex + 1);
	}
	if (AFGBeamHologram* Existing = State.Children[ChildIndex].Get())
	{
		return Existing;
	}

	const FName ChildName(*FString::Printf(TEXT("CurvedBeamSegment_%d"), ChildIndex));
	AFGBeamHologram* Child = Cast<AFGBeamHologram>(Parent->FindChildHologramByName(ChildName));
	if (!Child)
	{
		AFGHologram* Spawned = AFGHologram::SpawnChildHologramFromRecipe(Parent, ChildName, Parent->GetRecipe(), Parent->GetOwner(), Location);
		Child = Cast<AFGBeamHologram>(Spawned);
		if (!Child)
		{
			UE_LOG(LogCurvedBeams, Warning, TEXT("Could not spawn curve segment %d (got %s)"), ChildIndex, *GetNameSafe(Spawned));
			return nullptr;
		}
		Child->SetConstructionInstigator(Parent->GetConstructionInstigator());
	}
	State.Children[ChildIndex] = Child;
	return Child;
}

void FCurvedBeamsHooks::SetSegmentActive(AFGBeamHologram* Child, bool bActive)
{
	// A disabled child is neither built nor paid for. Disabling alone does not reliably toggle visibility.
	if (Child->IsDisabled() == bActive)
	{
		Child->SetDisabled(!bActive);
	}
	if (Child->IsHidden() == bActive)
	{
		Child->SetActorHiddenInGame(!bActive);
	}
}

void FCurvedBeamsHooks::DeactivateChildren(FCurveState& State, int32 FirstIndex)
{
	for (int32 i = FirstIndex; i < State.Children.Num(); ++i)
	{
		if (AFGBeamHologram* Child = State.Children[i].Get())
		{
			SetSegmentActive(Child, false);
		}
	}
}

void FCurvedBeamsHooks::PlaceSegment(AFGBeamHologram* Beam, const FSegment& Segment)
{
	Beam->SetActorLocationAndRotation(Segment.Location, Segment.Rotation);
	Beam->SetCurrentLength(Segment.Length);
}

float FCurvedBeamsHooks::GetBeamSize(const AFGBeamHologram* Hologram)
{
	return Hologram->mSize > 0.f ? Hologram->mSize : 100.f;
}

float FCurvedBeamsHooks::GetBeamMaxLength(const AFGBeamHologram* Hologram)
{
	return Hologram->mMaxLength > 0.f ? Hologram->mMaxLength : MaxSegmentLength;
}

// ---------------------------------------------------------------------------------------------------------------------
// Hooks
// ---------------------------------------------------------------------------------------------------------------------

void FCurvedBeamsHooks::Register()
{
	AFGBeamHologram* Sample = GetMutableDefault<AFGBeamHologram>();

	// Offer the "Curve" build mode on every beam hologram
	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGBeamHologram::GetSupportedBuildModes_Implementation, Sample,
		[](const AFGBeamHologram* Self, TArray<TSubclassOf<UFGBuildGunModeDescriptor>>& OutModes)
		{
			if (Self && Self->GetParentHologram() == nullptr)
			{
				OutModes.AddUnique(GetCurveModeClass());
			}
		});

	// Clicks: 1st fixes the start, 2nd fixes the end, 3rd builds
	SUBSCRIBE_METHOD_VIRTUAL(AFGBeamHologram::DoMultiStepPlacement, Sample,
		[](auto& Scope, AFGBeamHologram* Self, bool bIsInputFromARelease)
		{
			if (!IsCurveMode(Self))
			{
				return;
			}
			FCurveState& State = GetOrAddState(Self);
			switch (State.Step)
			{
			case ECurveStep::ChoosingStart:
				StartCurve(State, Self->GetActorTransform());
				FCurvedBeamsHints::SetScrollHint(Self, ECurvedBeamsScrollHint::SegmentLength);
				Scope.Override(false);
				break;
			case ECurveStep::ChoosingEnd:
				LockEnd(State);
				LayCurve(Self, State);
				FCurvedBeamsHints::SetScrollHint(Self, ECurvedBeamsScrollHint::ArcRadius);
				Scope.Override(false);
				break;
			case ECurveStep::ShapingCurve:
				Scope.Override(true);
				break;
			}
		});

	// Once the start is fixed, an invalid aim (sky, out of range) must not hide the curve:
	// remember whether the aim is usable, but always report it as valid.
	SUBSCRIBE_METHOD_VIRTUAL(AFGBeamHologram::IsValidHitResult, Sample,
		[](auto& Scope, const AFGBeamHologram* Self, const FHitResult& Hit)
		{
			FCurveState* State = FindActiveCurve(Self);
			if (!State)
			{
				return;
			}
			State->bAimValid = (State->Step == ECurveStep::ChoosingEnd) && Scope(Self, Hit);
			Scope.Override(true);
		});

	// While choosing the end, the vanilla snapping (end of another beam...) gives the end point.
	// Once the end is locked, or when the aim is unusable, nothing follows the aim.
	SUBSCRIBE_METHOD_VIRTUAL(AFGBeamHologram::TrySnapToActor, Sample,
		[](auto& Scope, AFGBeamHologram* Self, const FHitResult& Hit)
		{
			if (IsSpinnable(Self))
			{
				const bool bStartSnapped = Scope(Self, Hit);
				if (bStartSnapped)
				{
					ApplySpin(Self);
				}
				Scope.Override(bStartSnapped);
				return;
			}
			FCurveState* State = FindActiveCurve(Self);
			if (!State)
			{
				return;
			}
			bool bSnapped = false;
			if (State->Step == ECurveStep::ChoosingEnd && State->bAimValid)
			{
				bSnapped = Scope(Self, Hit);
				if (bSnapped)
				{
					State->End = Self->GetActorLocation();
					LayCurve(Self, *State);
				}
			}
			Scope.Override(bSnapped);
		});

	// Same with the vanilla placement (foundation grid, walls, ground), then every segment is laid along the arc
	SUBSCRIBE_METHOD_VIRTUAL(AFGBeamHologram::SetHologramLocationAndRotation, Sample,
		[](auto& Scope, AFGBeamHologram* Self, const FHitResult& Hit)
		{
			if (IsSpinnable(Self))
			{
				Scope(Self, Hit);
				ApplySpin(Self);
				return;
			}
			FCurveState* State = FindActiveCurve(Self);
			if (!State)
			{
				return;
			}
			if (State->Step == ECurveStep::ChoosingEnd && State->bAimValid)
			{
				Scope(Self, Hit);
				State->End = Self->GetActorLocation();
			}
			else
			{
				Scope.Cancel();
			}
			LayCurve(Self, *State);
		});

	// Scroll wheel: spin before placing (Curve mode), segment length while choosing the end,
	// angle of both ends once it is locked
	SUBSCRIBE_METHOD_VIRTUAL(AFGBuildableHologram::ScrollRotate, Sample,
		[](auto& Scope, AFGBuildableHologram* Self, int32 Delta, int32 Step)
		{
			if (Delta != 0 && IsSpinnable(Self))
			{
				// A remote player's scroll comes with that player's own step (see Server_Scroll below),
				// so the beam built by the server matches the preview whatever the server's own setting
				const APawn* Instigator = Self->GetConstructionInstigator();
				const bool bFromRemotePlayer = Self->HasAuthority() && Instigator && !Instigator->IsLocallyControlled();
				const double Degrees = bFromRemotePlayer
					? static_cast<double>(Delta)
					: FMath::Sign(Delta) * static_cast<double>(UCurvedBeamsConfig::GetRotationStepDegrees(Self));
				FPlayerChoices& PlayerChoices = GetChoices(Self);
				PlayerChoices.SpinDegrees = FMath::Fmod(PlayerChoices.SpinDegrees + Degrees + 360.0, 360.0);
				Scope.Cancel();
				return;
			}
			FCurveState* State = FindActiveCurve(Self);
			if (!State || Delta == 0)
			{
				return;
			}
			if (State->Step == ECurveStep::ShapingCurve)
			{
				StepAngle(*State, Delta);
				LayCurve(CastChecked<AFGBeamHologram>(Self), *State);
			}
			else
			{
				float& SegmentLength = GetChoices(Self).SegmentLength;
				SegmentLength = FMath::Clamp(SegmentLength + FMath::Sign(Delta) * SegmentLengthStep, MinSegmentLength, MaxSegmentLength);
			}
			Scope.Cancel();
		});

	// Multiplayer: a client sends its scroll to the server with its own rotation step in it,
	// since the server's setting may differ (only while a beam can be spun)
	SUBSCRIBE_METHOD(AFGBuildGun::Server_Scroll,
		[](auto& Scope, AFGBuildGun* Self, int32 Delta)
		{
			if (Delta == 0 || Self->HasAuthority())
			{
				return;
			}
			const UFGBuildGunStateBuild* BuildState = Cast<UFGBuildGunStateBuild>(Self->GetBuildGunStateFor(EBuildGunState::BGS_BUILD));
			if (!BuildState || Self->GetCurrentState() != BuildState)
			{
				return;
			}
			const AFGHologram* Hologram = BuildState->GetHologram();
			if (Hologram && IsSpinnable(Hologram))
			{
				Scope(Self, FMath::Sign(Delta) * UCurvedBeamsConfig::GetRotationStepDegrees(Hologram));
			}
		});

	// Switching build mode or building: start over.
	// (Right click cannot be used to step back: AFGHologram::HandleReset is too short to be hooked.)
	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGBuildableHologram::OnBuildModeChanged, Sample,
		[](AFGBuildableHologram* Self, TSubclassOf<UFGHologramBuildModeDescriptor> NewMode)
		{
			ResetCurve(Self);
		});

	SUBSCRIBE_METHOD_VIRTUAL_AFTER(AFGBuildableHologram::Construct, Sample,
		[](AActor* const& Result, AFGBuildableHologram* Self, TArray<AActor*>& OutChildren, FNetConstructionID ConstructionID)
		{
			ResetCurve(Self);
		});

	UE_LOG(LogCurvedBeams, Log, TEXT("Curved Beams hooks registered"));
}
