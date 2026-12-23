#include "UiUtils.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDataStream>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QTableWidget>
#include <QVariant>
#include <algorithm>
#include <cstddef>
#include <utility>

#include "Cafe.h"
#include "Theme.h"

namespace {

    QString itemMimeType() {
        return QStringLiteral("application/x-qabstractitemmodeldatalist");
    }

    struct DroppedMenuItem {
        QString name;
        bool isCombo = false;
    };

    DroppedMenuItem dishFromMime(const QMimeData* data) {
        QByteArray encoded = data->data(itemMimeType());
        QDataStream stream(&encoded, QIODevice::ReadOnly);
        while (!stream.atEnd()) {
            int row = 0;
            int column = 0;
            QMap<int, QVariant> roles;
            stream >> row >> column >> roles;
            QString name = roles.value(Qt::UserRole).toString();
            if (!name.isEmpty()) {
                return { name, roles.value(Qt::UserRole + 1).toBool() };
            }
        }
        return {};
    }

    class RowBox : public QWidget {
    public:
        using QWidget::QWidget;
        QSize sizeHint() const override {
            QSize s = layout() ? layout()->minimumSize() : QWidget::sizeHint();
            return s.expandedTo(minimumSize());
        }
        QSize minimumSizeHint() const override {
            return sizeHint();
        }
    };

}

TableDropFilter::TableDropFilter(QObject* parent, std::function<void(const QString&, bool)> onDropped)
    : QObject(parent), onDropped_(std::move(onDropped)) {}

bool TableDropFilter::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
        auto* dragEvent = static_cast<QDragMoveEvent*>(event);
        if (dragEvent->mimeData()->hasFormat(itemMimeType())) {
            dragEvent->acceptProposedAction();
        }
        else {
            dragEvent->ignore();
        }
        return true;
    }
    if (event->type() == QEvent::Drop) {
        auto* dropEvent = static_cast<QDropEvent*>(event);
        DroppedMenuItem dropped = dishFromMime(dropEvent->mimeData());
        if (dropped.name.isEmpty()) {
            dropEvent->ignore();
            return true;
        }
        dropEvent->setDropAction(Qt::CopyAction);
        dropEvent->accept();
        if (onDropped_) onDropped_(dropped.name, dropped.isCombo);
        return true;
    }
    return QObject::eventFilter(watched, event);
}

namespace UiUtils {

    QString q(const std::string& s) {
        return QString::fromStdString(s);
    }

    std::filesystem::path toPath(const QString& s) {
        return std::filesystem::path(s.toStdWString());
    }

    bool confirm(QWidget* parent, const QString& text) {
        return QMessageBox::question(parent, "Подтверждение", text) == QMessageBox::Yes;
    }

    void setupTable(QTableWidget* t, const QStringList& headers) {
        t->setColumnCount(headers.size());
        t->setHorizontalHeaderLabels(headers);
        t->setSelectionBehavior(QAbstractItemView::SelectRows);
        t->setSelectionMode(QAbstractItemView::SingleSelection);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->verticalHeader()->setVisible(false);
        t->verticalHeader()->setDefaultSectionSize(48);
        t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        t->setAlternatingRowColors(true);
    }

    void setupActionColumn(QTableWidget* t, int column) {
        t->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Fixed);
    }

    void fitActionColumn(QTableWidget* t, int column) {
        QHeaderView* header = t->horizontalHeader();
        QFont headerFont = header->font();
        headerFont.setBold(true);
        QFontMetrics headerFm(headerFont);
        QString headerText = t->horizontalHeaderItem(column)
            ? t->horizontalHeaderItem(column)->text()
            : QString();
        int needed = headerText.isEmpty() ? 0 : (headerFm.horizontalAdvance(headerText) + 26);

        QFontMetrics cellFm(t->font());
        for (int r = 0; r < t->rowCount(); ++r) {
            if (QWidget* w = t->cellWidget(r, column)) {
                needed = std::max(needed, w->sizeHint().width() + 4);
            }
            else if (QTableWidgetItem* item = t->item(r, column)) {
                needed = std::max(needed, cellFm.horizontalAdvance(item->text()) + 24);
            }
        }
        header->setSectionResizeMode(column, QHeaderView::Fixed);
        t->setColumnWidth(column, needed);
    }

    void prepareForm(QDialog& dialog, QFormLayout* form, int minWidth) {
        dialog.setMinimumWidth(minWidth);
        form->setRowWrapPolicy(QFormLayout::DontWrapRows);
        form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
        form->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        form->setHorizontalSpacing(14);
        form->setVerticalSpacing(10);
        form->setContentsMargins(18, 18, 18, 14);
    }

    QTableWidgetItem* cell(const QString& text, bool alignRight) {
        auto* item = new QTableWidgetItem(text);
        if (alignRight) item->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        return item;
    }

    QFrame* makeTopBar(QPushButton*& backButton, QLabel*& title, const QString& titleText) {
        auto* bar = new QFrame;
        bar->setObjectName("topBar");
        auto* layout = new QHBoxLayout(bar);
        backButton = new QPushButton("←");
        backButton->setProperty("back", true);
        title = new QLabel(titleText);
        title->setProperty("role", "title");
        layout->addWidget(backButton);
        layout->addWidget(title, 1);
        return bar;
    }

    QWidget* rowButtons(const std::vector<RowButton>& buttons, const UiCallbacks& callbacks) {
        auto* box = new RowBox;
        auto* layout = new QHBoxLayout(box);
        layout->setContentsMargins(6, 4, 6, 4);
        layout->setSpacing(6);

        int totalWidth = 12;
        for (std::size_t i = 0; i < buttons.size(); ++i) {
            const auto& item = buttons[i];
            auto* button = new QPushButton(item.text, box);
            button->setEnabled(item.enabled);
            button->setProperty("inTable", true);
            if (item.primary) button->setProperty("primary", true);
            if (item.danger) button->setProperty("danger", true);
            button->ensurePolished();

            QFont font = button->font();
            if (item.primary) font.setBold(true);
            QFontMetrics fm(font);
            int width = std::max(fm.horizontalAdvance(item.text) + 28, button->sizeHint().width() + 6);
            button->setFixedSize(width, 30);

            totalWidth += width + (i > 0 ? 6 : 0);
            std::function<void()> action = item.action;
            QObject::connect(button, &QPushButton::clicked, box, [callbacks, action]() {
                callbacks.act(action);
                });
            layout->addWidget(button);
        }
        layout->addStretch(1);
        box->setMinimumSize(totalWidth, 38);
        return box;
    }

    QWidget* stepper(int value, const std::function<void()>& onMinus,
        const std::function<void()>& onPlus, const UiCallbacks& callbacks) {
        auto* box = new RowBox;
        auto* layout = new QHBoxLayout(box);
        layout->setContentsMargins(6, 4, 6, 4);
        layout->setSpacing(6);
        auto* minus = new QPushButton("-", box);
        auto* label = new QLabel(QString::number(value), box);
        auto* plus = new QPushButton("+", box);
        minus->setProperty("compact", true);
        plus->setProperty("compact", true);
        minus->setFixedSize(30, 30);
        plus->setFixedSize(30, 30);
        label->setAlignment(Qt::AlignCenter);
        int labelWidth = std::max(30, label->fontMetrics().horizontalAdvance(label->text()) + 8);
        label->setMinimumWidth(labelWidth);
        layout->addStretch(1);
        layout->addWidget(minus);
        layout->addWidget(label);
        layout->addWidget(plus);
        layout->addStretch(1);
        QObject::connect(minus, &QPushButton::clicked, box, [callbacks, onMinus]() {
            callbacks.act(onMinus);
            });
        QObject::connect(plus, &QPushButton::clicked, box, [callbacks, onPlus]() {
            callbacks.act(onPlus);
            });
        box->setMinimumSize(12 + 30 + 6 + labelWidth + 6 + 30, 38);
        return box;
    }

    bool askPerson(QWidget* parent, const QString& title, QString& surname, QString& name,
        QString& phone, bool phoneEditable) {
        QDialog dialog(parent);
        dialog.setWindowTitle(title);
        auto* form = new QFormLayout(&dialog);
        prepareForm(dialog, form, 440);
        auto* surnameEdit = new QLineEdit(surname, &dialog);
        auto* nameEdit = new QLineEdit(name, &dialog);
        auto* phoneEdit = new QLineEdit(phone, &dialog);
        phoneEdit->setReadOnly(!phoneEditable);
        phoneEdit->setPlaceholderText("+375291234567");
        form->addRow("Фамилия:", surnameEdit);
        form->addRow("Имя:", nameEdit);
        form->addRow("Телефон:", phoneEdit);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        buttons->button(QDialogButtonBox::Ok)->setText("Сохранить");
        buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
        buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
        form->addRow(buttons);
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return false;
        surname = surnameEdit->text();
        name = nameEdit->text();
        phone = phoneEdit->text();
        return true;
    }

    bool askDish(QWidget* parent, const QString& title, bool isNew, DishFormData& data) {
        QDialog dialog(parent);
        dialog.setWindowTitle(title);
        auto* form = new QFormLayout(&dialog);
        prepareForm(dialog, form, 520);

        auto* nameEdit = new QLineEdit(data.name, &dialog);
        auto* priceEdit = new QLineEdit(QString::number(data.price, 'f', 2), &dialog);
        priceEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,6}([.,][0-9]{1,2})?"), priceEdit));

        auto* amountEdit = new QLineEdit(QString::number(data.amount), &dialog);
        amountEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,4}"), amountEdit));
        auto* unitBox = new QComboBox(&dialog);
        unitBox->addItem("г");
        unitBox->addItem("мл");
        unitBox->setCurrentText(data.unit);
        unitBox->setMinimumWidth(90);
        auto* amountRow = new QHBoxLayout;
        amountRow->addWidget(amountEdit, 1);
        amountRow->addWidget(unitBox);

        auto* madeBox = new QCheckBox("Готовится под заказ (остаток не ведётся)", &dialog);
        madeBox->setChecked(data.madeToOrder);

        QLineEdit* portionsEdit = nullptr;
        if (isNew) {
            portionsEdit = new QLineEdit(QString::number(data.portions), &dialog);
            portionsEdit->setValidator(new QRegularExpressionValidator(QRegularExpression("[0-9]{1,4}"), portionsEdit));
            portionsEdit->setEnabled(!data.madeToOrder);
            QObject::connect(madeBox, &QCheckBox::toggled, portionsEdit, [portionsEdit](bool checked) {
                portionsEdit->setEnabled(!checked);
                });
        }

        auto* ingredientsEdit = new QLineEdit(data.ingredients, &dialog);
        ingredientsEdit->setPlaceholderText("через запятую: мука, соль, вода");

        form->addRow("Название:", nameEdit);
        form->addRow("Цена:", priceEdit);
        form->addRow("Вес / объём:", amountRow);
        form->addRow("", madeBox);
        if (portionsEdit != nullptr) form->addRow("Остаток порций:", portionsEdit);
        form->addRow("Состав:", ingredientsEdit);

        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
        buttons->button(QDialogButtonBox::Ok)->setText("Сохранить");
        buttons->button(QDialogButtonBox::Ok)->setProperty("primary", true);
        buttons->button(QDialogButtonBox::Cancel)->setText("Отмена");
        form->addRow(buttons);

        double parsedPrice = 0.0;
        int parsedAmount = 0;
        int parsedPortions = 0;
        QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog,
            [&dialog, priceEdit, amountEdit, portionsEdit, &parsedPrice, &parsedAmount, &parsedPortions]() {
                QString priceText = priceEdit->text().trimmed();
                priceText.replace(',', '.');
                bool priceOk = false;
                parsedPrice = priceText.toDouble(&priceOk);
                bool amountOk = true;
                parsedAmount = amountEdit->text().isEmpty() ? 0 : amountEdit->text().toInt(&amountOk);
                bool portionsOk = true;
                if (portionsEdit != nullptr) {
                    parsedPortions = portionsEdit->text().isEmpty() ? 0 : portionsEdit->text().toInt(&portionsOk);
                }
                if (!priceOk || !amountOk || !portionsOk) {
                    QMessageBox::warning(&dialog, "Некорректные данные", "Проверьте цену, вес и остаток: нужны числа.");
                    return;
                }
                dialog.accept();
            });
        QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        if (dialog.exec() != QDialog::Accepted) return false;

        data.name = nameEdit->text();
        data.price = parsedPrice;
        data.amount = parsedAmount;
        data.unit = unitBox->currentText();
        data.madeToOrder = madeBox->isChecked();
        if (isNew) data.portions = data.madeToOrder ? 0 : parsedPortions;
        data.ingredients = ingredientsEdit->text();
        return true;
    }

    QColor categoryColor(const Cafe& cafe, const std::string& categoryName) {
        const Category* category = cafe.menu().categories().findIf(
            [&categoryName](const Category& c) { return c.name() == categoryName; });
        int idx = (category != nullptr && category->colorIndex() >= 0) ? category->colorIndex() : 0;
        return QColor(Theme::categoryPalette[static_cast<std::size_t>(idx % Theme::categoryPaletteSize)]);
    }

    void chooseEmployeeDialog(QWidget* parent, Cafe& cafe, const std::string& phone) {
        const EmployeePtr* found = cafe.staff().all().findIf(
            [&phone](const EmployeePtr& e) { return e->phone() == phone; });
        std::string password;
        if (found != nullptr && (*found)->isAdmin()) {
            bool ok = false;
            QString text = QInputDialog::getText(parent, "Вход администратора",
                "Введите пароль администратора:",
                QLineEdit::Password, "", &ok);
            if (!ok) return;
            password = text.toStdString();
        }
        cafe.selectEmployee(phone, password);
    }

}