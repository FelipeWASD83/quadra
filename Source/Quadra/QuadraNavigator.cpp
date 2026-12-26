#include "QuadraNavigator.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"

namespace
{
	constexpr double FirstRepeat = 0.4;
	constexpr double NextRepeats = 0.11;
	constexpr double StickPress = 0.5;
	constexpr double StickRelease = 0.3;

	bool IsTyping(const FSlateApplication& App)
	{
		const TSharedPtr<SWidget> Widget = App.GetKeyboardFocusedWidget();
		return Widget.IsValid() && Widget->GetTypeAsString().Contains(TEXT("EditableText"));
	}

	FVector2D DirectionOf(const FKey& Key, bool bArrows)
	{
		if (Key == EKeys::Gamepad_DPad_Up || (bArrows && Key == EKeys::Up)) { return FVector2D(0.0, -1.0); }
		if (Key == EKeys::Gamepad_DPad_Down || (bArrows && Key == EKeys::Down)) { return FVector2D(0.0, 1.0); }
		if (Key == EKeys::Gamepad_DPad_Left || (bArrows && Key == EKeys::Left)) { return FVector2D(-1.0, 0.0); }
		if (Key == EKeys::Gamepad_DPad_Right || (bArrows && Key == EKeys::Right)) { return FVector2D(1.0, 0.0); }
		return FVector2D::ZeroVector;
	}

	FSlateRect RectOf(const SWidget& Widget)
	{
		return Widget.GetCachedGeometry().GetLayoutBoundingRect();
	}
}

void FQuadraNavigator::Register(const TSharedRef<SButton>& Button, TFunction<void()> OnAccept, bool bPreferred)
{
	Entries.RemoveAllSwap([](const FEntry& E) { return !E.Button.IsValid(); });
	Entries.Add({ Button, MoveTemp(OnAccept), bPreferred });
}

int32 FQuadraNavigator::PriorityOf(const TSharedRef<SButton>& Button, const SWidget*& OutRoot)
{
	OutRoot = nullptr;
	int32 Priority = INDEX_NONE;
	TSharedPtr<SWidget> Child = Button;
	while (Child.IsValid())
	{
		if (!Child->GetVisibility().IsVisible())
		{
			return INDEX_NONE;
		}
		const TSharedPtr<SWidget> Parent = Child->GetParentWidget();
		// The pages a switcher is not showing still think they are visible.
		if (Parent.IsValid() && Parent->GetType() == FName(TEXT("SWidgetSwitcher"))
			&& StaticCastSharedPtr<SWidgetSwitcher>(Parent)->GetActiveWidget() != Child)
		{
			return INDEX_NONE;
		}
		if (!OutRoot)
		{
			if (const TSharedPtr<FQuadraLayer> Layer = Child->GetMetaData<FQuadraLayer>())
			{
				OutRoot = Child.Get();
				Priority = Layer->Priority;
			}
		}
		Child = Parent;
	}
	return Priority;
}

int32 FQuadraNavigator::TopPriority() const
{
	int32 Top = INDEX_NONE;
	for (const FEntry& E : Entries)
	{
		if (const TSharedPtr<SButton> B = E.Button.Pin())
		{
			const SWidget* Unused = nullptr;
			Top = FMath::Max(Top, PriorityOf(B.ToSharedRef(), Unused));
		}
	}
	return Top;
}

TArray<TSharedRef<SButton>> FQuadraNavigator::Reachable() const
{
	TArray<TSharedRef<SButton>> Result;
	int32 Top = INDEX_NONE;
	for (const FEntry& E : Entries)
	{
		const TSharedPtr<SButton> B = E.Button.Pin();
		const SWidget* Unused = nullptr;
		const int32 Priority = B.IsValid() ? PriorityOf(B.ToSharedRef(), Unused) : INDEX_NONE;
		if (Priority == INDEX_NONE || Priority < Top || !B->IsEnabled() || B->GetCachedGeometry().GetLocalSize().IsNearlyZero())
		{
			continue;
		}
		if (Priority > Top)
		{
			Result.Reset();
			Top = Priority;
		}
		Result.Add(B.ToSharedRef());
	}
	return Result;
}

void FQuadraNavigator::SetFocus(const TSharedPtr<SButton>& Button)
{
	Focused = Button;
	if (!Button.IsValid())
	{
		return;
	}
	const SWidget* NewRoot = nullptr;
	PriorityOf(Button.ToSharedRef(), NewRoot);
	Root = NewRoot;
	Remembered.Add(NewRoot, { Button, FVector2D(RectOf(*Button).GetCenter()) });
	for (TSharedPtr<SWidget> Parent = Button->GetParentWidget(); Parent.IsValid(); Parent = Parent->GetParentWidget())
	{
		if (Parent->GetType() == FName(TEXT("SScrollBox")))
		{
			StaticCastSharedPtr<SScrollBox>(Parent)->ScrollDescendantIntoView(Button, false, EDescendantScrollDestination::IntoView, 24.f);
			break;
		}
	}
}

void FQuadraNavigator::FocusDefault()
{
	const TArray<TSharedRef<SButton>> Buttons = Reachable();
	if (Buttons.Num() == 0)
	{
		Focused.Reset();
		return;
	}
	const SWidget* NewRoot = nullptr;
	PriorityOf(Buttons[0], NewRoot);
	if (const FMemory* Last = Remembered.Find(NewRoot))
	{
		TSharedPtr<SButton> Same = Last->Button.Pin();
		if (!Same.IsValid())
		{
			constexpr double SamePlace = 24.0;
			const TSharedRef<SButton>* Found = Buttons.FindByPredicate([Last](const TSharedRef<SButton>& B) { return FVector2D::Distance(FVector2D(RectOf(*B).GetCenter()), Last->Center) < SamePlace; });
			Same = Found ? TSharedPtr<SButton>(*Found) : nullptr;
		}
		if (Same.IsValid() && Buttons.Contains(Same.ToSharedRef()))
		{
			SetFocus(Same);
			return;
		}
	}
	TSharedPtr<SButton> Best;
	double BestScore = TNumericLimits<double>::Max();
	for (const TSharedRef<SButton>& B : Buttons)
	{
		const FEntry* Entry = Entries.FindByPredicate([&B](const FEntry& E) { return E.Button.Pin() == B; });
		const FSlateRect R = RectOf(*B);
		const double Score = R.Top * 4.0 + R.Left - (Entry && Entry->bPreferred ? 1.0e6 : 0.0);
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = B;
		}
	}
	SetFocus(Best);
}

bool FQuadraNavigator::Move(const FVector2D& Direction)
{
	const TArray<TSharedRef<SButton>> Buttons = Reachable();
	const TSharedPtr<SButton> Now = Focused.Pin();
	if (!bVisible || !Now.IsValid() || !Buttons.Contains(Now.ToSharedRef()))
	{
		bVisible = true;
		FocusDefault();
		return Focused.IsValid();
	}
	const FSlateRect From = RectOf(*Now);
	const bool bHorizontal = Direction.X != 0.0;
	TSharedPtr<SButton> Best;
	double BestScore = TNumericLimits<double>::Max();
	for (const TSharedRef<SButton>& B : Buttons)
	{
		if (B == Now)
		{
			continue;
		}
		const FSlateRect To = RectOf(*B);
		const FVector2D Delta(To.GetCenter() - From.GetCenter());
		const double Ahead = bHorizontal ? Delta.X * Direction.X : Delta.Y * Direction.Y;
		if (Ahead <= 1.0)
		{
			continue;
		}
		// Distance between edges along the way, and how far the two are from sharing a row or column.
		const double Gap = FMath::Max(0.0, static_cast<double>(bHorizontal
			? (Direction.X > 0.0 ? To.Left - From.Right : From.Left - To.Right)
			: (Direction.Y > 0.0 ? To.Top - From.Bottom : From.Top - To.Bottom)));
		const double Apart = FMath::Max(0.0, static_cast<double>(bHorizontal
			? FMath::Max(To.Top - From.Bottom, From.Top - To.Bottom)
			: FMath::Max(To.Left - From.Right, From.Left - To.Right)));
		const double Off = FMath::Abs(bHorizontal ? Delta.Y : Delta.X);
		// Something in the same row or column always wins over something diagonal.
		if (Apart > 0.0 && Apart > Ahead * 2.0)
		{
			continue;
		}
		const double Score = Gap + Ahead * 0.25 + Apart * 4.0 + Off * 0.3;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = B;
		}
	}
	if (!Best.IsValid())
	{
		return false;
	}
	SetFocus(Best);
	return true;
}

bool FQuadraNavigator::Accept()
{
	const TSharedPtr<SButton> B = Focused.Pin();
	if (!bVisible || !B.IsValid() || !B->IsEnabled() || !Reachable().Contains(B.ToSharedRef()))
	{
		return false;
	}
	const FEntry* Entry = Entries.FindByPredicate([&B](const FEntry& E) { return E.Button.Pin() == B; });
	if (Entry && Entry->OnAccept)
	{
		// Copied: the click may rebuild the screen and the list of buttons with it.
		const TFunction<void()> OnAccept = Entry->OnAccept;
		OnAccept();
	}
	return true;
}

void FQuadraNavigator::Hold(const FVector2D& Direction)
{
	Held = Direction;
	NextRepeat = FPlatformTime::Seconds() + FirstRepeat;
	Move(Direction);
}

void FQuadraNavigator::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
{
	if (IsSuspended && IsSuspended())
	{
		Held = FVector2D::ZeroVector;
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (!Held.IsZero() && Now >= NextRepeat)
	{
		NextRepeat = Now + NextRepeats;
		Move(Held);
	}
	// The screen changed under the focus (opened, closed, another tab): it goes to where it was, or to the main action.
	if (bVisible)
	{
		const TSharedPtr<SButton> B = Focused.Pin();
		const bool bLost = !B.IsValid() || !Reachable().Contains(B.ToSharedRef());
		if (!bLost)
		{
			LostSince = 0.0;
		}
		else if (LostSince == 0.0)
		{
			LostSince = Now;
		}
		// Two frames of grace: a list made again as the screen opens has no size yet, and the memory would be lost.
		else if (Now - LostSince > 0.05)
		{
			LostSince = 0.0;
			FocusDefault();
		}
	}
}

bool FQuadraNavigator::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	if (IsSuspended && IsSuspended())
	{
		return false;
	}
	const FKey Key = InKeyEvent.GetKey();
	const bool bPadKey = Key.IsGamepadKey();
	const bool bTyping = IsTyping(SlateApp);
	if (!bPadKey && InKeyEvent.IsControlDown())
	{
		return false;
	}
	bPad = bPadKey;
	const int32 Top = TopPriority();
	const bool bScreen = Top >= WindowPriority;
	// Over the city the arrows belong to the camera until the focus is on the interface.
	const bool bKeysAreOurs = bScreen || bVisible;
	const FVector2D Direction = DirectionOf(Key, bKeysAreOurs && !(bTyping && (Key == EKeys::Left || Key == EKeys::Right)));
	if (!Direction.IsZero())
	{
		// The system repeats too fast: the first press moves, the timer in Tick repeats.
		if (!InKeyEvent.IsRepeat())
		{
			if (bTyping)
			{
				SlateApp.SetAllUserFocusToGameViewport();
			}
			Hold(Direction);
		}
		return true;
	}
	if (Key == EKeys::Tab)
	{
		if (!bVisible)
		{
			bVisible = true;
			FocusDefault();
		}
		else if (!Move(FVector2D(InKeyEvent.IsShiftDown() ? -1.0 : 1.0, 0.0)))
		{
			Move(FVector2D(0.0, InKeyEvent.IsShiftDown() ? -1.0 : 1.0));
		}
		return true;
	}
	if ((Key == EKeys::Enter && !bTyping && bKeysAreOurs) || (Key == EKeys::Gamepad_FaceButton_Bottom && bKeysAreOurs))
	{
		if (InKeyEvent.IsRepeat())
		{
			return true;
		}
		if (!bVisible)
		{
			bVisible = true;
			FocusDefault();
			return true;
		}
		Accept();
		return true;
	}
	if (Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Gamepad_RightShoulder)
	{
		return OnShoulder && OnShoulder(Key == EKeys::Gamepad_LeftShoulder ? -1 : 1);
	}
	if (Key == EKeys::Gamepad_FaceButton_Right || (Key == EKeys::Escape && !bTyping))
	{
		// One step at a time: first the open screen, then the focus over the city, then the game's own cancel.
		if (bScreen || (bVisible && Top >= PanelPriority))
		{
			return OnBack && OnBack();
		}
		if (bVisible)
		{
			bVisible = false;
			return true;
		}
		return Key == EKeys::Gamepad_FaceButton_Right && OnBack && OnBack();
	}
	return false;
}

bool FQuadraNavigator::HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	if (!DirectionOf(InKeyEvent.GetKey(), true).IsZero())
	{
		Held = FVector2D::ZeroVector;
	}
	return false;
}

bool FQuadraNavigator::HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InEvent)
{
	const FKey Key = InEvent.GetKey();
	if (FMath::Abs(InEvent.GetAnalogValue()) > StickPress)
	{
		bPad = true;
	}
	if (Key != EKeys::Gamepad_LeftX && Key != EKeys::Gamepad_LeftY)
	{
		return false;
	}
	(Key == EKeys::Gamepad_LeftX ? Stick.X : Stick.Y) = InEvent.GetAnalogValue();
	if ((IsSuspended && IsSuspended()) || TopPriority() < WindowPriority)
	{
		return false;
	}
	const double Size = Stick.GetAbsMax();
	if (Size < StickRelease)
	{
		if (!bStickArmed)
		{
			Held = FVector2D::ZeroVector;
		}
		bStickArmed = true;
	}
	else if (Size > StickPress && bStickArmed)
	{
		bStickArmed = false;
		bPad = true;
		Hold(FMath::Abs(Stick.X) > FMath::Abs(Stick.Y) ? FVector2D(FMath::Sign(Stick.X), 0.0) : FVector2D(0.0, -FMath::Sign(Stick.Y)));
	}
	return true;
}

bool FQuadraNavigator::HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	if (MouseEvent.GetCursorDelta().SizeSquared() > 4.f)
	{
		bVisible = false;
		bPad = false;
	}
	return false;
}

bool FQuadraNavigator::HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	bVisible = false;
	bPad = false;
	return false;
}
