#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "Input/Events.h"
#include "Types/ISlateMetaData.h"

class SButton;
class SWidget;

/** Marks the root of a screen: buttons under the visible root of the highest priority are the ones that can be reached. */
class FQuadraLayer : public ISlateMetaData
{
public:
	SLATE_METADATA_TYPE(FQuadraLayer, ISlateMetaData)
	explicit FQuadraLayer(int32 InPriority) : Priority(InPriority) {}
	const int32 Priority;
};

/**
 * Keyboard and controller in every screen. Slate's own focus is not used: the game viewport keeps it (Enhanced Input
 * reads from there), and this processor moves a focus of its own between the buttons FQuadraUi creates, choosing the
 * closest one in the direction asked.
 *
 * In a menu the arrows, Enter, D-pad, left stick and A work right away. Over the city the arrows still move the
 * camera: Tab (or the D-pad) puts the focus on the interface and Esc or B gives the keys back to the city.
 */
class FQuadraNavigator : public IInputProcessor, public TSharedFromThis<FQuadraNavigator>
{
public:
	/** Priority from which the screen owns the arrows and Enter. */
	static constexpr int32 HudPriority = 0;
	/** A panel beside the city: it takes the focus, but the arrows still move the camera until the focus is on it. */
	static constexpr int32 PanelPriority = 5;
	static constexpr int32 WindowPriority = 10;
	static constexpr int32 MenuPriority = 20;

	void Register(const TSharedRef<SButton>& Button, TFunction<void()> OnAccept, bool bPreferred);
	/** Goes back one screen; false when there is nothing open. */
	TFunction<bool()> OnBack;
	/** True while something else needs the raw keys (rebinding a key). */
	TFunction<bool()> IsSuspended;
	/** Previous or next tab (LB and RB). */
	TFunction<bool(int32)> OnShoulder;

	bool IsFocused(const SWidget* Widget) const { return bVisible && Focused.IsValid() && Focused.Pin().Get() == Widget; }
	bool IsFocusVisible() const { return bVisible; }
	bool IsUsingPad() const { return bPad; }
	TSharedPtr<SButton> GetFocused() const { return Focused.Pin(); }
	/** The buttons that can be reached right now, for the test and for the navigation itself. */
	TArray<TSharedRef<SButton>> Reachable() const;
	int32 TopPriority() const;

	bool Move(const FVector2D& Direction);
	bool Accept();
	void FocusDefault();
	/** Puts the focus on a button, scrolling to it. */
	void FocusOn(const TSharedPtr<SButton>& Button) { bVisible = true; SetFocus(Button); }
	void ClearFocus() { bVisible = false; }

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InEvent) override;
	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("QuadraNavigator"); }

private:
	struct FEntry
	{
		TWeakPtr<SButton> Button;
		/** SButton::SimulateClick does not exist in Shipping, so the action comes along. */
		TFunction<void()> OnAccept;
		bool bPreferred = false;
	};
	/** Priority of the screen the button is on; INDEX_NONE if it cannot be seen. OutRoot is that screen. */
	static int32 PriorityOf(const TSharedRef<SButton>& Button, const SWidget*& OutRoot);
	void SetFocus(const TSharedPtr<SButton>& Button);
	void Hold(const FVector2D& Direction);

	TArray<FEntry> Entries;
	TWeakPtr<SButton> Focused;
	/** Where the focus was on each screen, so coming back lands on the same button. */
	struct FMemory
	{
		TWeakPtr<SButton> Button;
		/** Lists are made again when their screen opens: then the button at the same place takes the focus. */
		FVector2D Center = FVector2D::ZeroVector;
	};
	TMap<const SWidget*, FMemory> Remembered;
	/** When the focus was lost on a screen that is still being laid out (a list made again as it opens). */
	double LostSince = 0.0;
	const SWidget* Root = nullptr;
	bool bVisible = false;
	bool bPad = false;
	FVector2D Held = FVector2D::ZeroVector;
	FVector2D Stick = FVector2D::ZeroVector;
	bool bStickArmed = true;
	double NextRepeat = 0.0;
};
