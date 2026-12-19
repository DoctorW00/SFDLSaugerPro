#ifndef PROGRESSBARDELEGATE_H
#define PROGRESSBARDELEGATE_H

#include <QStyledItemDelegate>
#include <QStyleOptionProgressBar>
#include <QPainter>

class ProgressBarDelegate : public QStyledItemDelegate
{
public:
    explicit ProgressBarDelegate(QObject *parent = nullptr)
        : QStyledItemDelegate(parent), m_column(-1) {}

    void setColumn(int column) { m_column = column; }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        if (m_column >= 0 && index.column() == m_column) {
            // Draw progress bar matching screenshot: red border, dark inner, white text
            int value = index.data(Qt::DisplayRole).toInt();

            painter->save();

            QRect rect = option.rect.adjusted(4, 4, -4, -4);

            // Dark background with red border (matches screenshot style)
            painter->setBrush(QColor(30, 30, 30));
            painter->setPen(QPen(QColor(200, 50, 50), 1));
            painter->drawRoundedRect(rect, 3, 3);

            // Progress fill - red gradient
            if (value > 0) {
                int progressWidth = static_cast<int>(rect.width() * value / 100.0);
                QRect progressRect(rect.x(), rect.y(), progressWidth, rect.height());

                QLinearGradient grad(progressRect.topLeft(), progressRect.bottomLeft());
                grad.setColorAt(0.0, QColor(231, 76, 60));   // lighter red top
                grad.setColorAt(1.0, QColor(192, 57, 43));   // darker red bottom
                painter->setBrush(grad);
                painter->setPen(Qt::NoPen);
                painter->drawRoundedRect(progressRect, 3, 3);
            }

            // White percentage text centered on entire bar (matches screenshot)
            if (value >= 0) {
                painter->setPen(QColor(255, 255, 255));
                QFont font = painter->font();
                font.setBold(true);
                font.setPointSize(8);
                painter->setFont(font);
                QString text = QString::number(value) + "%";
                painter->drawText(rect, Qt::AlignCenter, text);
            }

            painter->restore();
        } else {
            // Default painting for other columns
            QStyledItemDelegate::paint(painter, option, index);
        }
    }

private:
    int m_column;
};

#endif // PROGRESSBARDELEGATE_H
