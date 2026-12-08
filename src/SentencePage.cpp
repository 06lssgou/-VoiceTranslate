#include "SentencePage.h"

#include <QDebug>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QVBoxLayout>

namespace {
const QVector<QPair<QString, QString>>& sentenceBank() {
    static const QVector<QPair<QString, QString>> bank = {
        {QStringLiteral("我每天早上七点起床去上课。"),
         QStringLiteral("I get up at seven every morning and go to class.")},
        {QStringLiteral("图书馆里很安静，大家都在认真看书。"),
         QStringLiteral("It is very quiet in the library, and everyone is reading carefully.")},
        {QStringLiteral("由于下雨，运动会推迟到了下周。"),
         QStringLiteral("Because of the rain, the sports meeting was put off until next week.")},
        {QStringLiteral("学好一门外语需要长期坚持。"),
         QStringLiteral("Learning a foreign language well requires long-term persistence.")},
        {QStringLiteral("他花了两个小时才完成这份报告。"),
         QStringLiteral("It took him two hours to finish the report.")},
        {QStringLiteral("随着科技的发展，人们的生活越来越方便。"),
         QStringLiteral("With the development of technology, people's lives are becoming more and more convenient.")},
        {QStringLiteral("保护环境是每个人的责任。"),
         QStringLiteral("Protecting the environment is everyone's responsibility.")},
        {QStringLiteral("这所学校有来自全国各地的学生。"),
         QStringLiteral("This school has students from all over the country.")},
        {QStringLiteral("我打算毕业后去大城市工作。"),
         QStringLiteral("I plan to work in a big city after graduation.")},
        {QStringLiteral("只有努力学习，我们才能实现自己的梦想。"),
         QStringLiteral("Only by studying hard can we realize our dreams.")},
        {QStringLiteral("他因为生病没来上课。"),
         QStringLiteral("He didn't come to class because he was ill.")},
        {QStringLiteral("这个问题比我们想象的要复杂得多。"),
         QStringLiteral("This problem is much more complicated than we imagined.")},
        {QStringLiteral("越来越多的人开始关注健康饮食。"),
         QStringLiteral("More and more people are paying attention to healthy eating.")},
        {QStringLiteral("老师鼓励我们多参加社会实践活动。"),
         QStringLiteral("The teacher encourages us to take part in more social practice activities.")},
        {QStringLiteral("网络使人与人之间的交流更加方便。"),
         QStringLiteral("The Internet makes communication between people more convenient.")},
        {QStringLiteral("会议原定于九点开始，但推迟了半小时。"),
         QStringLiteral("The meeting was supposed to start at nine, but it was delayed by half an hour.")},
        {QStringLiteral("我们在火车站附近找到了一家便宜的旅馆。"),
         QStringLiteral("We found a cheap hotel near the railway station.")},
        {QStringLiteral("他既会说英语，也会说法语。"),
         QStringLiteral("He can speak both English and French.")},
        {QStringLiteral("我们应该珍惜时间，不要浪费每一分钟。"),
         QStringLiteral("We should cherish time and not waste a single minute.")},
        {QStringLiteral("这座桥建于一百多年前，至今仍然结实。"),
         QStringLiteral("This bridge was built more than a hundred years ago and is still strong today.")},
        {QStringLiteral("她一边听音乐，一边做作业。"),
         QStringLiteral("She listens to music while doing her homework.")},
        {QStringLiteral("如果你想进步，就必须不断练习。"),
         QStringLiteral("If you want to make progress, you must keep practicing.")},
        {QStringLiteral("他们计划明年暑假去云南旅行。"),
         QStringLiteral("They plan to travel to Yunnan next summer vacation.")},
        {QStringLiteral("随着人口的增长，住房问题变得日益严重。"),
         QStringLiteral("With the growth of population, the housing problem is becoming more and more serious.")},
        {QStringLiteral("我们应当养成早睡早起的好习惯。"),
         QStringLiteral("We should form the good habit of going to bed early and getting up early.")},
        {QStringLiteral("这次考试比上次难，但我觉得发挥得不错。"),
         QStringLiteral("This exam was harder than the last one, but I think I did well.")},
        {QStringLiteral("他不但在课堂上认真听讲，而且课后常向老师请教。"),
         QStringLiteral("He not only listens carefully in class but also often asks the teacher for advice after class.")},
        {QStringLiteral("为了保护眼睛，看手机的时间不宜过长。"),
         QStringLiteral("In order to protect your eyes, you shouldn't look at your phone for too long.")},
        {QStringLiteral("我的家乡这些年发生了很大的变化。"),
         QStringLiteral("Great changes have taken place in my hometown over the years.")},
        {QStringLiteral("他建议我们出发前先看天气预报。"),
         QStringLiteral("He suggested that we check the weather forecast before setting off.")},
        {QStringLiteral("会议的主题是如何提高工作效率。"),
         QStringLiteral("The topic of the meeting is how to improve work efficiency.")},
        {QStringLiteral("许多年轻人选择在网上购物，因为既便宜又方便。"),
         QStringLiteral("Many young people choose to shop online because it is both cheap and convenient.")},
        {QStringLiteral("运动员们为比赛做好了充分准备。"),
         QStringLiteral("The athletes have made full preparations for the competition.")},
        {QStringLiteral("春节是中国最重要的传统节日。"),
         QStringLiteral("The Spring Festival is the most important traditional festival in China.")},
        {QStringLiteral("他没有告诉我们迟到的原因。"),
         QStringLiteral("He didn't tell us the reason for being late.")},
        {QStringLiteral("请把窗户关好，以免着凉。"),
         QStringLiteral("Please close the windows so that you don't catch a cold.")},
        {QStringLiteral("这项工作需要团队合作，一个人很难完成。"),
         QStringLiteral("This job requires teamwork; it is hard for one person to finish it.")},
        {QStringLiteral("经过多年努力，他终于在科学研究上取得了突破。"),
         QStringLiteral("After years of effort, he finally made a breakthrough in scientific research.")},
        {QStringLiteral("学校附近新开了一家书店，书的价格很便宜。"),
         QStringLiteral("A new bookstore has opened near the school, and the books there are cheap.")},
        {QStringLiteral("我宁愿在家看书，也不愿出去逛街。"),
         QStringLiteral("I would rather read at home than go shopping.")},
        {QStringLiteral("交通拥堵是大城市面临的主要问题之一。"),
         QStringLiteral("Traffic congestion is one of the main problems facing big cities.")},
        {QStringLiteral("她的发言给大家留下了深刻的印象。"),
         QStringLiteral("Her speech left a deep impression on everyone.")},
        {QStringLiteral("我们建议你每天坚持锻炼半小时。"),
         QStringLiteral("We suggest that you exercise for half an hour every day.")},
        {QStringLiteral("只有在实践中，我们才能真正掌握知识。"),
         QStringLiteral("Only in practice can we truly master knowledge.")},
        {QStringLiteral("这家公司为员工提供了良好的培训机会。"),
         QStringLiteral("This company provides good training opportunities for its employees.")},
        {QStringLiteral("随着互联网的普及，远程办公成为可能。"),
         QStringLiteral("With the popularization of the Internet, remote work has become possible.")},
        {QStringLiteral("他把所有的精力都投入到了学习上。"),
         QStringLiteral("He has devoted all his energy to his studies.")},
        {QStringLiteral("尽管遇到了很多困难，他们仍然没有放弃。"),
         QStringLiteral("Although they met with many difficulties, they still didn't give up.")},
        {QStringLiteral("我们希望在未来的日子里继续保持联系。"),
         QStringLiteral("We hope to keep in touch in the days to come.")},
        {QStringLiteral("读万卷书，行万里路。"),
         QStringLiteral("Read ten thousand books and travel ten thousand miles.")},
    };
    return bank;
}
} // namespace

SentencePage::SentencePage(QWidget* parent) : QWidget(parent) {
    m_head = new QLabel(this);
    m_head->setObjectName(QStringLiteral("headLine"));

    m_zhEnBtn = new QPushButton(QStringLiteral("中 → 英"), this);
    m_enZhBtn = new QPushButton(QStringLiteral("英 → 中"), this);
    for (QPushButton* b : {m_zhEnBtn, m_enZhBtn}) {
        b->setObjectName(QStringLiteral("modeBtn"));
        b->setCheckable(true);
        b->setAutoExclusive(true);
    }
    m_zhEnBtn->setChecked(true);

    auto* topRow = new QHBoxLayout;
    topRow->addWidget(m_head, 1);
    topRow->addWidget(m_zhEnBtn);
    topRow->addWidget(m_enZhBtn);

    m_prompt = new QLabel(this);
    m_prompt->setObjectName(QStringLiteral("quizChinese"));
    m_prompt->setAlignment(Qt::AlignCenter);
    m_prompt->setWordWrap(true);

    m_input = new QLineEdit(this);
    m_input->setObjectName(QStringLiteral("quizEdit"));
    m_input->setPlaceholderText(QStringLiteral("写下你的翻译，回车提交"));

    m_btn = new QPushButton(QStringLiteral("提交"), this);
    m_btn->setObjectName(QStringLiteral("translateBtn"));
    m_btn->setDefault(true);

    m_ref = new QLabel(this);
    m_ref->setObjectName(QStringLiteral("cardMeaning"));
    m_ref->setAlignment(Qt::AlignCenter);
    m_ref->setWordWrap(true);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);
    root->addLayout(topRow);
    root->addStretch(1);
    root->addWidget(m_prompt);
    root->addSpacing(4);
    root->addWidget(m_input);
    root->addWidget(m_btn, 0, Qt::AlignHCenter);
    root->addWidget(m_ref);
    root->addStretch(1);

    connect(m_zhEnBtn, &QPushButton::clicked, this, [this]() { setDirection(true); });
    connect(m_enZhBtn, &QPushButton::clicked, this, [this]() { setDirection(false); });
    connect(m_btn, &QPushButton::clicked, this, &SentencePage::submit);
    connect(m_input, &QLineEdit::returnPressed, this, &SentencePage::submit);

    setDirection(true);
}

void SentencePage::activate() {
    if (!m_locked)
        m_input->setFocus();
}

void SentencePage::setDirection(bool zhToEn) {
    m_zhToEn = zhToEn;
    m_order.clear();
    for (int i = 0; i < sentenceBank().size(); ++i)
        m_order.append(i);
    for (int i = m_order.size() - 1; i > 0; --i) {
        const int j = QRandomGenerator::global()->bounded(i + 1);
        m_order.swapItemsAt(i, j);
    }
    m_input->setPlaceholderText(
        zhToEn ? QStringLiteral("写下你的英文翻译，回车提交")
               : QStringLiteral("写下你的中文翻译，回车提交"));
    qInfo() << "[sentence] direction" << (zhToEn ? "zh->en" : "en->zh");
    nextQuestion();
}

void SentencePage::nextQuestion() {
    if (m_order.isEmpty()) {
        for (int i = 0; i < sentenceBank().size(); ++i)
            m_order.append(i);
        for (int i = m_order.size() - 1; i > 0; --i) {
            const int j = QRandomGenerator::global()->bounded(i + 1);
            m_order.swapItemsAt(i, j);
        }
    }
    m_index = m_order.takeLast();

    const auto& pair = sentenceBank().at(m_index);
    m_prompt->setText(m_zhToEn ? pair.first : pair.second);
    m_head->setText(QStringLiteral("第 %1 句").arg(sentenceBank().size() - m_order.size()));
    m_input->clear();
    m_input->setEnabled(true);
    m_input->setFocus();
    m_btn->setText(QStringLiteral("提交"));
    m_btn->setEnabled(true);
    m_ref->clear();
    m_locked = false;
}

void SentencePage::submit() {
    if (m_locked) {
        nextQuestion();
        return;
    }
    if (m_input->text().trimmed().isEmpty()) {
        m_input->setFocus();
        return;
    }

    const auto& pair = sentenceBank().at(m_index);
    const QString expected = m_zhToEn ? pair.second : pair.first;
    m_ref->setText(QStringLiteral("标准译文：") + expected);
    qInfo() << "[sentence] reference shown";

    m_locked = true;
    m_input->setEnabled(false);
    m_btn->setText(QStringLiteral("下一句"));
    m_btn->setFocus();
}
