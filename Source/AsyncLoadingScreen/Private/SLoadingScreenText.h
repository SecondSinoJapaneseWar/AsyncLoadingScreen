#pragma once

#include "Framework/Application/SlateApplication.h"
#include "Framework/Text/PlainTextLayoutMarshaller.h"
#include "Framework/Text/SlateTextLayout.h"
#include "Fonts/FontCache.h"
#include "Internationalization/Culture.h"
#include "LoadingScreenSettings.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SNullWidget.h"

namespace LoadingScreenText
{
inline bool NeedsPreparation()
{
	const FString& Language = FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName();
	return Language == TEXT("ar") || Language == TEXT("th");
}

inline FSlateFontInfo GetScriptFont(FSlateFontInfo Font)
{
	Font.FontObject = nullptr;
	if (FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName() == TEXT("th"))
	{
		static const TSharedRef<const FCompositeFont> ThaiFont = []
		{
			TSharedRef<FCompositeFont> Composite = MakeShared<FCompositeFont>(*FCoreStyle::GetDefaultFont());
			FCompositeSubFont& Thai = Composite->SubTypefaces.AddDefaulted_GetRef();
			Thai.CharacterRanges.Add(FInt32Range::Inclusive(0x0E00, 0x0E7F));
			Thai.Typeface.Fonts.Emplace(TEXT("Regular"),
				FPaths::EngineContentDir() / TEXT("Slate/Fonts/NotoSansThai-Regular.ttf"),
				EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			return TSharedRef<const FCompositeFont>(Composite);
		}();
		Font.CompositeFont = ThaiFont;
	}
	else
	{
		Font.CompositeFont = FCoreStyle::GetDefaultFont();
	}
	return Font;
}

struct FPreparedText
{
	struct FLine
	{
		FShapedGlyphSequenceRef Glyphs;
		FVector2f Size;
		float Y;
	};

	TArray<FLine> Lines;
	FVector2D Size = FVector2D::ZeroVector;

	void Draw(const FGeometry& Geometry, FSlateWindowElementList& Elements, int32 Layer,
		FVector2f Origin, FLinearColor Color, ETextJustify::Type Justification, float Width) const
	{
		for (const FLine& Line : Lines)
		{
			const float SpareWidth = FMath::Max(0.0f, Width - Line.Size.X);
			const float X = Justification == ETextJustify::Right ? SpareWidth :
				Justification == ETextJustify::Center ? SpareWidth * 0.5f : 0.0f;
			FSlateDrawElement::MakeShapedText(Elements, Layer,
				Geometry.ToPaintGeometry(Line.Size, FSlateLayoutTransform(Origin + FVector2f(X, Line.Y))),
				Line.Glyphs, ESlateDrawEffect::None, Color, FLinearColor::Transparent);
		}
	}
};

using FPreparedTextPtr = TSharedPtr<const FPreparedText>;

inline FPreparedTextPtr Prepare(const FText& Text, const FSlateFontInfo& Font, float WrapWidth = 0.0f)
{
	TSharedRef<FPreparedText> Prepared = MakeShared<FPreparedText>();
	if (Text.IsEmpty())
	{
		return Prepared;
	}

	// HarfBuzz shapes on the game thread. The loading thread paints the completed glyph runs.
	const FSlateFontInfo ScriptFont = GetScriptFont(Font);
	const TSharedRef<FSlateTextLayout> Layout = FSlateTextLayout::Create(&SNullWidget::NullWidget.Get(), FTextBlockStyle().SetFont(ScriptFont));
	FPlainTextLayoutMarshaller::Create()->SetText(Text.ToString(), *Layout);
	Layout->SetWrappingWidth(WrapWidth);
	Layout->SetWrappingPolicy(ETextWrappingPolicy::AllowPerCharacterWrapping);
	Layout->UpdateIfNeeded();

	const TSharedRef<FSlateFontCache> FontCache = FSlateApplication::Get().GetRenderer()->GetFontCache();
	for (const FTextLayout::FLineView& Line : Layout->GetLineViews())
	{
		const FString& LineSource = *Layout->GetLineModels()[Line.ModelIndex].Text;
		FShapedGlyphSequenceRef Glyphs = FontCache->ShapeBidirectionalText(*LineSource, Line.Range.BeginIndex,
			Line.Range.Len(), ScriptFont, 1.0f, Line.TextBaseDirection, ETextShapingMethod::Auto);
		const FVector2f LineSize(Glyphs->GetMeasuredWidth(), Line.Size.Y);
		Prepared->Lines.Add({MoveTemp(Glyphs), LineSize, static_cast<float>(Line.Offset.Y)});
		Prepared->Size.X = FMath::Max(Prepared->Size.X, static_cast<double>(LineSize.X));
		Prepared->Size.Y = FMath::Max(Prepared->Size.Y, Line.Offset.Y + LineSize.Y);
	}
	return Prepared;
}

struct FPreparedProgressText
{
	FString Stage;
	FString Detail;
	FPreparedTextPtr StageGlyphs;
	FPreparedTextPtr DetailGlyphs;
};

inline FCriticalSection ProgressTextMutex;
inline FPreparedProgressText ProgressText;

inline void PrepareProgress(const FText& Stage, const FText& Detail)
{
	if (!NeedsPreparation())
	{
		return;
	}

	FPreparedProgressText Updated;
	{
		FScopeLock Lock(&ProgressTextMutex);
		Updated = ProgressText;
	}

	const FSlateFontInfo Font = GetDefault<ULoadingScreenSettings>()->GetReadableFont(false);
	if (!Updated.StageGlyphs || Updated.Stage != Stage.ToString())
	{
		Updated.Stage = Stage.ToString();
		Updated.StageGlyphs = Prepare(Stage, Font, Font.Size * 11.0f);
	}
	if (!Updated.DetailGlyphs || Updated.Detail != Detail.ToString())
	{
		Updated.Detail = Detail.ToString();
		Updated.DetailGlyphs = Prepare(Detail, Font, Font.Size * 15.0f);
	}

	FScopeLock Lock(&ProgressTextMutex);
	ProgressText = MoveTemp(Updated);
}

inline FPreparedTextPtr GetProgress(bool bStage)
{
	FScopeLock Lock(&ProgressTextMutex);
	return bStage ? ProgressText.StageGlyphs : ProgressText.DetailGlyphs;
}

class SPreparedText final : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SPreparedText)
		: _Color(FLinearColor::White), _Justification(ETextJustify::Left), _VariantIndex(0) {}
		SLATE_ATTRIBUTE(FPreparedTextPtr, Text)
		SLATE_ARGUMENT(FSlateColor, Color)
		SLATE_ARGUMENT(ETextJustify::Type, Justification)
		SLATE_ARGUMENT(TArray<FPreparedTextPtr>, Variants)
		SLATE_ARGUMENT(int32, VariantIndex)
	SLATE_END_ARGS()

	void Construct(const FArguments& Args)
	{
		Text = Args._Text;
		Color = Args._Color;
		Justification = Args._Justification;
		Variants = Args._Variants;
		VariantIndex = Args._VariantIndex;
		ForceVolatile(Text.IsBound() || Variants.Num() > 1);
	}

	void SelectVariant(int32 Index)
	{
		VariantIndex = Index;
		Invalidate(EInvalidateWidgetReason::Layout);
	}

	FVector2D ComputeDesiredSize(float) const override
	{
		const FPreparedTextPtr Prepared = GetText();
		return Prepared ? Prepared->Size : FVector2D::ZeroVector;
	}

	int32 OnPaint(const FPaintArgs&, const FGeometry& Geometry, const FSlateRect&,
		FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool) const override
	{
		if (const FPreparedTextPtr Prepared = GetText())
		{
			Prepared->Draw(Geometry, Elements, Layer, FVector2f::ZeroVector,
				Style.GetColorAndOpacityTint() * Color.GetColor(Style), Justification, Geometry.GetLocalSize().X);
		}
		return Layer;
	}

private:
	FPreparedTextPtr GetText() const
	{
		return Variants.IsEmpty() ? Text.Get(FPreparedTextPtr()) : Variants[VariantIndex];
	}

	TAttribute<FPreparedTextPtr> Text;
	FSlateColor Color;
	ETextJustify::Type Justification = ETextJustify::Left;
	TArray<FPreparedTextPtr> Variants;
	int32 VariantIndex = 0;
};
}
