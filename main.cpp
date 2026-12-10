#include <QApplication>
#include <QWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QLabel>
#include <QComboBox>
#include <QSpinBox>
#include <QSlider>
#include <QPainter>
#include <QPaintEvent>
#include <QRandomGenerator>
#include <algorithm>
#include <functional>
#include <vector>


struct Node {
    int   value;
    Node* next;
};

enum VisPhase {
    PhaseMove,      // индекс(ы) только что переместились
    PhaseBlink,     // мигаем сравниваемые элементы
    PhaseAction     // выполняем сравнение / обмен
};

// ============================================================

//Структура которя описывает текущее состояние шага. Посмотрите на параметры. Можно модифицировать
struct State {
    Node* head;
    int   size;
    int   maxValue;

    int   algo;                 // 0 Bubble, 1 Insertion

    int   genMin;
    int   genMax;
    int   arrayType;

    // Индексы алгоритма
    int   pass;
    Node* iNode;                // внешний индекс  → ЗЕЛЁНЫЙ
    Node* jNode;                // внутренний индекс → ЖЁЛТЫЙ
    Node* prevJ;                // узел перед jNode (нужен, чтобы вставить элемент перед j)
    Node* minNode;              // для Selection
    int   key;                  // значение вставляемого элемента (Insertion)
    bool  innerStarted;

    // Подсветка сравнения
    Node* comparing1;
    Node* comparing2;

    // Управление фазами
    VisPhase phase;
    int      blinkLeft;         // сколько тиков мигания осталось

    int   comparisons;
    int   swaps;

    bool  running;
    bool  finished;
    int   speedMs;
};


//Состояние объявляем глобальным
State g;

// ============================================================
//                     Для списка
// ============================================================

Node* createNode(int value)
{
    Node* n = new Node;
    n->value = value;
    n->next  = nullptr;
    return n;
}

// Подумайте, почему тут двойной указатель. Напришите ответ в комментариях кода
//
// ОТВЕТ: почему двойной указатель?
// Функция должна не только удалить все узлы, но и ИЗМЕНИТЬ саму переменную head
// в вызывающем коде (записать в неё nullptr), иначе после очистки она хранила бы
// адрес уже освобождённой памяти ("висячий" указатель).
// В Си/Си++ аргументы передаются по значению: если передать просто Node* head,
// функция получит КОПИЮ адреса, и присваивание head = nullptr внутри функции
// снаружи не будет видно. Передав Node** (адрес переменной head), мы через *head
// меняем оригинал.
//
void clearList(Node** head)
{
    Node* cur = *head;
    while (cur) {
        Node* next = cur->next;   // сначала запоминаем адрес следующего,
        delete cur;               // потом освобождаем текущий (иначе потеряем связь)
        cur = next;
    }
    *head = nullptr;              // список пуст - голову обнуляем
}

//Создание списка из массива
// Элементы добавляются в хвост, порядок в списке совпадает с порядком в массиве.
// Старый список (если был) нужно очистить заранее с помощью clearList.
void buildListFromArray(Node** head, int *mas, int size)
{
    *head = nullptr;
    Node* tail = nullptr;                 // указатель на последний элемент (чтобы не искать хвост каждый раз)

    for (int ix = 0; ix < size; ix++) {
        Node* n = createNode(mas[ix]);
        if (*head == nullptr)             // список пустой - новый узел становится головой
            *head = n;
        else
            tail->next = n;               // иначе присоединяем после хвоста
        tail = n;
    }
}


int findMax(Node* head)
{
    if (!head) return 1;
    int m = head->value;
    for (Node* p = head->next; p; p = p->next)
        if (p->value > m) m = p->value;
    return m;
}

// ============================================================
//                     Генерация данных. Тут используем вашу функцию по генерации данных
// ============================================================

// Случайное число из диапазона [lo, hi]
static int randInRange(int lo, int hi)
{
    return QRandomGenerator::global()->bounded(lo, hi + 1);
}

// Создаёт динамический массив из size элементов со значениями из [minVal, maxVal].
// type: 0 - случайный, 1 - обратный порядок (по убыванию),
//       2 - почти отсортированный, 3 - мало уникальных значений.
// Память выделена через new[], освобождать вызывающий код должен через delete[].
int* createArray(int size, int minVal, int maxVal, int type)
{
    if (minVal > maxVal) std::swap(minVal, maxVal);

    int* arr = new int[size];

    switch (type) {
    case 1:     // обратный порядок: случайные значения, упорядоченные по убыванию
        for (int ix = 0; ix < size; ix++) arr[ix] = randInRange(minVal, maxVal);
        std::sort(arr, arr + size, std::greater<int>());
        break;

    case 2:     // почти отсортированный: по возрастанию + несколько перестановок
        for (int ix = 0; ix < size; ix++) arr[ix] = randInRange(minVal, maxVal);
        std::sort(arr, arr + size);
        for (int k = 0; k < std::max(2, size / 8); k++)
            std::swap(arr[randInRange(0, size - 1)], arr[randInRange(0, size - 1)]);
        break;

    case 3: {   // мало уникальных: выбираем 3 значения и заполняем ими массив
        int pool[3];
        for (int k = 0; k < 3; k++) pool[k] = randInRange(minVal, maxVal);
        for (int ix = 0; ix < size; ix++) arr[ix] = pool[randInRange(0, 2)];
        break;
    }

    default:    // случайный
        for (int ix = 0; ix < size; ix++) arr[ix] = randInRange(minVal, maxVal);
        break;
    }
    return arr;
}

void generateNewData()
{
    //Тут задается общее количество элементов. и генерируются данные
    const int SIZE = 16;

    clearList(&g.head);                                   // удаляем старый список (нет утечки памяти)

    int *arr = createArray(SIZE, g.genMin, g.genMax, g.arrayType);
    buildListFromArray(&g.head, arr, SIZE);
    delete[] arr;                                         // массив больше не нужен - данные уже в списке

    //Инициализация состояния g
    g.size     = SIZE;
    g.maxValue = findMax(g.head);
    if (g.maxValue < 1) g.maxValue = 1;
}

// ============================================================
void resetAlgorithmState()
{
    g.pass         = 0;
    g.iNode        = g.head;
    g.jNode        = nullptr;
    g.prevJ        = nullptr;
    g.minNode      = nullptr;
    g.key          = 0;
    g.innerStarted = false;

    g.comparing1   = nullptr;
    g.comparing2   = nullptr;

    g.phase        = PhaseMove;
    g.blinkLeft    = 0;

    g.comparisons  = 0;
    g.swaps        = 0;

    g.running      = false;
    g.finished     = false;

    // Сортировка вставками: первый элемент уже считается отсортированным,
    // поэтому "вставляемый" элемент i начинается со второго узла.
    if (g.algo == 1 && g.head)
        g.iNode = g.head->next;
}

// ============================================================
//          ПОШАГОВЫЕ АЛГОРИТМЫ С ФАЗАМИ ВИЗУАЛИЗАЦИИ
//
//  Типичный цикл одного сравнения:
//    PhaseMove  → показали, куда переехали индексы (зелёный/жёлтый)
//    PhaseBlink → мигаем пару красным
//    PhaseAction→ делаем сравнение/обмен и готовим следующий ход
// ============================================================

void startBlink(Node* a, Node* b)
{
    g.comparing1 = a;
    g.comparing2 = b;
    g.blinkLeft  = 5;          // количество переключений
    g.phase      = PhaseBlink;
}

// -------------------- Bubble --------------------
bool stepBubble()
{
    if (!g.head || g.size < 2) return true;

    // --- PhaseMove: двигаем j ---
    if (g.phase == PhaseMove) {
        if (!g.innerStarted) {
            g.jNode = g.head;
            g.innerStarted = true;
            // показали начальное положение j
            return false;
        }

        if (g.jNode && g.jNode->next) {
            // Готовимся сравнивать текущую пару → запускаем мигание
            startBlink(g.jNode, g.jNode->next);
            return false;
        }

        // Конец прохода
        g.pass++;
        g.innerStarted = false;
        g.jNode = nullptr;
        g.comparing1 = g.comparing2 = nullptr;

        if (g.pass >= g.size - 1)
            return true;

        g.phase = PhaseMove;
        return false;
    }

    // --- PhaseBlink обрабатывается в onTimer (просто мигаем) ---

    // --- PhaseAction: реальное сравнение ---
    if (g.phase == PhaseAction) {
        g.comparing1 = g.jNode;
        g.comparing2 = g.jNode->next;
        g.comparisons++;

        if (g.jNode->value > g.jNode->next->value) {
            std::swap(g.jNode->value, g.jNode->next->value);
            g.swaps++;
        }

        // Сдвигаем j дальше
        g.jNode = g.jNode->next;
        g.comparing1 = g.comparing2 = nullptr;
        g.phase = PhaseMove;       // следующий тик покажет новое положение j
        return false;
    }

    return false;
}

// -------------------- Insertion --------------------
//
// Идея для односвязного списка (назад ходить нельзя, поэтому ищем позицию с головы):
//   - слева от iNode находится отсортированная часть списка;
//   - iNode (зелёный) - элемент, который нужно вставить, его значение запоминаем в key;
//   - j (жёлтый) идёт с головы вправо и сравнивается с key, пока j->value <= key;
//   - как только найден j с j->value > key, узел iNode вырезается из списка
//     и вставляется ПЕРЕД j (перевешиваются указатели next, значения не копируются);
//   - если j дошёл до iNode - элемент уже стоит на своём месте.
//
bool stepInsertion()
{
    if (!g.head || g.size < 2) return true;

    // --- PhaseMove: двигаем j / начинаем новый проход ---
    if (g.phase == PhaseMove) {
        if (!g.innerStarted) {
            if (!g.iNode) return true;          // неотсортированных элементов не осталось

            g.key          = g.iNode->value;    // запоминаем вставляемое значение
            g.jNode        = g.head;            // поиск позиции начинаем с головы
            g.prevJ        = nullptr;
            g.innerStarted = true;
            return false;                       // показали i и начальное положение j
        }

        if (g.jNode == g.iNode) {
            // j дошёл до вставляемого элемента: он больше или равен всем слева,
            // значит стоит на месте. Сдвигаем i на следующий элемент.
            g.iNode        = g.iNode->next;
            g.innerStarted = false;
            g.jNode        = nullptr;
            g.prevJ        = nullptr;
            return false;
        }

        // Готовимся сравнивать j с key -> мигание
        startBlink(g.jNode, g.iNode);
        return false;
    }

    // --- PhaseBlink обрабатывается в onTimer (просто мигаем) ---

    // --- PhaseAction: сравнение и, если нужно, вставка ---
    if (g.phase == PhaseAction) {
        g.comparisons++;

        if (g.jNode->value > g.key) {
            // Нашли позицию: вставляем iNode перед jNode.
            // 1) находим узел перед iNode и считаем, сколько элементов "сдвинулось" вправо
            Node* prevI  = g.jNode;
            int   shifted = 1;
            while (prevI->next != g.iNode) {
                prevI = prevI->next;
                shifted++;
            }

            // 2) вырезаем iNode из текущего места
            Node* nextI = g.iNode->next;
            prevI->next = nextI;

            // 3) вставляем перед jNode (порядок присваиваний важен - иначе потеряем часть списка)
            g.iNode->next = g.jNode;
            if (g.prevJ)
                g.prevJ->next = g.iNode;
            else
                g.head = g.iNode;               // вставили перед головой - голова новая

            g.swaps += shifted;

            // 4) следующий неотсортированный элемент
            g.iNode        = nextI;
            g.innerStarted = false;
            g.jNode        = nullptr;
            g.prevJ        = nullptr;
        } else {
            // j->value <= key: идём дальше
            g.prevJ = g.jNode;
            g.jNode = g.jNode->next;
        }

        g.comparing1 = g.comparing2 = nullptr;
        g.phase = PhaseMove;
        return false;
    }

    return false;
}

// ============================================================
//                   Рисуем bars. Эту функцию смотрим внимательно
// ============================================================

void drawBars(QPainter &p, int w, int h)
{
    p.fillRect(0, 0, w, h, QColor(24, 24, 30));

    if (!g.head || g.size == 0) return;

    int gap = 3;
    int barW = (w - 24) / g.size - gap;
    if (barW < 6) barW = 6;

    int maxH = h - 72;     // сверху оставляем место под две строки легенды
    int x = 12;

    bool blinkOn = (g.blinkLeft % 2 == 1);

    // Для сортировки вставками: узлы до iNode - отсортированная часть списка
    bool sortedZone = true;

    for (Node* node = g.head; node; node = node->next) {
        int barH = (node->value * maxH) / g.maxValue;
        if (barH < 4) barH = 4;
        int y = h - barH - 32;

        if (node == g.iNode) sortedZone = false;

        QColor color(55, 140, 210);   // обычный (для вставок - отсортированный)
        if (g.algo == 1 && !sortedZone)
            color = QColor(105, 110, 130);   // ещё не отсортированный

        // Жёлтый — внутренний индекс j
        if (node == g.jNode)
            color = QColor(240, 190, 40);

        // Зелёный — внешний индекс i (приоритет выше)
        if (node == g.iNode)
            color = QColor(45, 185, 85);

        // Красный — сравнение / мигание (самый высокий приоритет)
        if (node == g.comparing1 || node == g.comparing2) {
            if (g.phase == PhaseBlink && g.blinkLeft > 0)
                color = blinkOn ? QColor(255, 65, 65) : QColor(90, 30, 30);
            else
                color = QColor(230, 60, 60);
        }

        p.setBrush(color);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(x, y, barW, barH, 4, 4);

        // значение
        p.setPen(QColor(220, 220, 220));
        p.setFont(QFont("Segoe UI", 9));
        p.drawText(x - 1, h - 24, barW + 2, 18,
                   Qt::AlignHCenter | Qt::AlignTop,
                   QString::number(node->value));

        x += barW + gap;
    }

    // Легенда
    p.setPen(QColor(160, 160, 160));
    p.setFont(QFont("Segoe UI", 10));
    if (g.algo == 1) {
        p.drawText(12, 18, "Зелёный = i (вставляемый элемент)    Жёлтый = j (поиск позиции)    Красный + мигание = сравнение j с key");
        p.drawText(12, 36, "Синий = отсортированная часть    Серый = ещё не отсортировано");
        if (g.innerStarted) {
            p.setPen(QColor(45, 185, 85));
            p.drawText(w - 130, 36, QString("key = %1").arg(g.key));
        }
    } else {
        p.drawText(12, 18, "Зелёный = i (внешний)    Жёлтый = j (внутренний)    Красный + мигание = сравнение");
    }
}

// ============================================================
//                    Здесь виджеты. Нужны нам для организации визуального интерфейса. Это Классы.
// ============================================================

class Canvas : public QWidget
{
    Q_OBJECT
public:
    explicit Canvas(QWidget *parent = nullptr) : QWidget(parent) {
        setMinimumHeight(330);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        drawBars(p, width(), height());
    }
};

class MainWindow : public QWidget
{
    Q_OBJECT
public:
    //Создаем окно
    MainWindow(QWidget *parent = nullptr) : QWidget(parent)
    {
        setWindowTitle("Визуализация сортировок — наглядные индексы (Qt 5.15)");
        resize(960, 660);

        comboAlgo = new QComboBox;
        comboAlgo->addItem("Bubble Sort");
        comboAlgo->addItem("Insertion Sort");



        comboType = new QComboBox;
        comboType->addItem("Случайный");
        comboType->addItem("Обратный порядок");
        comboType->addItem("Почти отсортированный");
        comboType->addItem("Мало уникальных");

        spinMin = new QSpinBox;
        spinMin->setRange(1, 999);
        spinMin->setValue(5);
        spinMin->setPrefix("от ");

        spinMax = new QSpinBox;
        spinMax->setRange(1, 999);
        spinMax->setValue(99);
        spinMax->setPrefix("до ");

        btnGenerate = new QPushButton("Сгенерировать");

        sliderSpeed = new QSlider(Qt::Horizontal);
        sliderSpeed->setRange(50, 800);
        sliderSpeed->setValue(220);
        sliderSpeed->setMinimumWidth(150);
        lblSpeed = new QLabel("220 мс");

        btnStart = new QPushButton("Старт");
        btnPause = new QPushButton("Пауза");
        btnReset = new QPushButton("Сброс");

        statsLabel = new QLabel;
        statsLabel->setStyleSheet("font-size: 14px; color: #e0e0e0; padding: 4px;");

        canvas = new Canvas;

        QHBoxLayout *row1 = new QHBoxLayout;
        row1->addWidget(new QLabel("Алгоритм:"));
        row1->addWidget(comboAlgo);
        row1->addSpacing(12);
        row1->addWidget(new QLabel("Тип:"));
        row1->addWidget(comboType);
        row1->addSpacing(8);
        row1->addWidget(spinMin);
        row1->addWidget(spinMax);
        row1->addWidget(btnGenerate);
        row1->addStretch();

        QHBoxLayout *row2 = new QHBoxLayout;
        row2->addWidget(new QLabel("Скорость:"));
        row2->addWidget(sliderSpeed);
        row2->addWidget(lblSpeed);
        row2->addSpacing(20);
        row2->addWidget(btnStart);
        row2->addWidget(btnPause);
        row2->addWidget(btnReset);
        row2->addStretch();

        QVBoxLayout *mainLay = new QVBoxLayout(this);
        mainLay->addLayout(row1);
        mainLay->addLayout(row2);
        mainLay->addWidget(statsLabel);
        mainLay->addWidget(canvas, 1);

        timer = new QTimer(this);

        connect(timer, &QTimer::timeout, this, &MainWindow::onTimer);

        connect(btnStart,    &QPushButton::clicked, this, &MainWindow::onStart);
        connect(btnPause,    &QPushButton::clicked, this, &MainWindow::onPause);
        connect(btnReset,    &QPushButton::clicked, this, &MainWindow::onReset);
        connect(btnGenerate, &QPushButton::clicked, this, &MainWindow::onGenerate);
        connect(comboAlgo,   QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, &MainWindow::onAlgoChanged);
        connect(sliderSpeed, &QSlider::valueChanged, this, &MainWindow::onSpeedChanged);

        g.head = nullptr;
        g.genMin = 5;
        g.genMax = 99;
        g.arrayType = 0;
        g.speedMs = 220;
        g.algo = 0;

        generateNewData();
        resetAlgorithmState();
        updateStats();
        canvas->update();
    }

    ~MainWindow() { clearList(&(g.head)); }

private slots:
    void onTimer()
    {
        if (!g.running || g.finished) return;

        // ----- Фаза мигания -----
        if (g.phase == PhaseBlink) {
            if (g.blinkLeft > 0) {
                g.blinkLeft--;
                canvas->update();
                return;
            }
            // Мигание закончилось → переходим к действию
            g.phase = PhaseAction;
            // сразу выполняем действие в этом же тике
        }

        // ----- Движение индексов или действие -----
        bool done = false;

        // Разберитесь, как работает оператор switch!!!!!!!

        switch (g.algo) {
        case 0: done = stepBubble();     break;
        case 1: done = stepInsertion();  break;

        }

        updateStats();
        canvas->update();

        if (done) {
            g.finished = true;
            g.running  = false;
            timer->stop();
            btnStart->setText("Старт");
            statsLabel->setText(statsLabel->text() + "   Готово");
        }
    }

    void onStart()
    {
        if (g.finished) {
            resetAlgorithmState();
            canvas->update();
        }
        g.running  = true;
        g.finished = false;
        timer->start(g.speedMs);
        btnStart->setText("Идёт...");
    }

    void onPause()
    {
        if (!g.running) return;
        g.running = false;
        timer->stop();
        btnStart->setText("Старт");
    }

    void onReset()
    {
        timer->stop();
        generateNewData();
        resetAlgorithmState();
        updateStats();
        canvas->update();
        btnStart->setText("Старт");
    }

    void onGenerate()
    {
        timer->stop();
        g.genMin    = spinMin->value();
        g.genMax    = spinMax->value();
        g.arrayType = comboType->currentIndex();
        generateNewData();
        resetAlgorithmState();
        updateStats();
        canvas->update();
        btnStart->setText("Старт");
    }

    void onAlgoChanged(int index)
    {
        g.algo = index;
        onReset();
    }

    void onSpeedChanged(int value)
    {
        g.speedMs = value;
        lblSpeed->setText(QString("%1 мс").arg(value));
        if (g.running)
            timer->setInterval(value);
    }

private:
    //Обновление статуса
    void updateStats()
    {
        // Объявляем массив указателей на строковые литералы - названия алгоритмов.
        // Индекс в массиве совпадает с g.algo (и с порядком пунктов в comboAlgo).
        const char* names[] = {"Bubble", "Insertion"};

        statsLabel->setText(
            QString("[%1]   Сравнений: %2    Обменов: %3    Элементов: %4")
                .arg(names[g.algo])
                .arg(g.comparisons)
                .arg(g.swaps)
                .arg(g.size));
    }

    //Объявляем указатели на виджеты
    QComboBox   *comboAlgo;
    QComboBox   *comboType;
    QSpinBox    *spinMin;
    QSpinBox    *spinMax;
    QPushButton *btnGenerate;
    QSlider     *sliderSpeed;
    QLabel      *lblSpeed;
    QPushButton *btnStart;
    QPushButton *btnPause;
    QPushButton *btnReset;
    QLabel      *statsLabel;
    Canvas      *canvas;
    QTimer      *timer;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    app.setStyle("Fusion");

    MainWindow w;
    w.show();

    return app.exec();
}


