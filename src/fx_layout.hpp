#pragma once
#include "widgets.hpp"
#include <QFormLayout>
#include <QComboBox>
#include <QSlider>
#include <algorithm>

inline void configureFxForm(QFormLayout* form)
{
    form->setRowWrapPolicy(QFormLayout::WrapLongRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
}

inline void compactFxCombo(QComboBox* combo)
{
    combo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    combo->setMinimumContentsLength(4);
    combo->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
}

inline void compactFxNumber(NumericSlider* row,QDoubleSpinBox* number)
{
    row->layout()->setSpacing(4);
    if(auto* slider=row->findChild<QSlider*>())
        slider->setMinimumWidth(28);
    // Theme padding is normally intended for a tall spinbox with arrow buttons.
    // Keep the text editor's line box and its full signed value inside this compact row.
    number->setStyleSheet("QDoubleSpinBox { min-height:0; padding:0px 3px; border:1px solid palette(mid); }"
                         "QDoubleSpinBox:focus { border-color:palette(highlight); }");
    number->ensurePolished();
    const auto metrics=number->fontMetrics();
    const int textWidth=std::max(metrics.horizontalAdvance(number->locale().toString(number->minimum(),'f',number->decimals())),
                                 metrics.horizontalAdvance(number->locale().toString(number->maximum(),'f',number->decimals())));
    number->setFixedWidth(std::max(62,textWidth+16));
    // OBS's spin editor reserves six logical pixels inside the outer frame.
    const int height=std::max(26,metrics.height()+8);
    number->setFixedHeight(height);
    row->setFixedHeight(height);
    row->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
}

