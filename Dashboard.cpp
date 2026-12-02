

#include <SFML/Graphics.hpp>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <cmath>
#include <optional>

#include "WeeklyHistory.h"

using namespace std;

const unsigned int WIDTH = 1100;
const unsigned int HEIGHT = 760;

void drawText(
    sf::RenderWindow& window,
    sf::Font& font,
    const string& value,
    unsigned int size,
    float x,
    float y,
    sf::Color color = sf::Color::White)
{
    sf::Text text(font, value, size);
    text.setPosition({x, y});
    text.setFillColor(color);
    window.draw(text);
}

void drawCard(
    sf::RenderWindow& window,
    float x,
    float y,
    float width,
    float height)
{
    sf::RectangleShape card({width, height});
    card.setPosition({x, y});
    card.setFillColor(sf::Color(35, 43, 62));
    card.setOutlineColor(sf::Color(58, 70, 95));
    card.setOutlineThickness(1);
    window.draw(card);
}

float getPercentage(const DailyStat& day)
{
    if (day.scheduled <= 0)
        return 0;

    return min(
        100.0f,
        static_cast<float>(day.completed) /
        day.scheduled * 100.0f
    );
}

void drawBarChart(
    sf::RenderWindow& window,
    sf::Font& font,
    const vector<DailyStat>& data)
{
    drawCard(window, 35, 165, 650, 275);

    drawText(
        window, font,
        "Weekly Activity Completion",
        21, 60, 185
    );

    float chartBottom = 385;
    float chartHeight = 150;
    float barWidth = 42;
    float gap = 42;

    if (data.empty())
    {
        drawText(
            window, font,
            "No weekly records available.",
            17, 190, 285,
            sf::Color(180, 195, 220)
        );
        return;
    }

    for (size_t i = 0; i < data.size() && i < 7; i++)
    {
        float percentage = getPercentage(data[i]);
        float barHeight = chartHeight * percentage / 100;

        float x = 85 + static_cast<float>(i) *
                  (barWidth + gap);

        sf::RectangleShape bar({barWidth, barHeight});

        bar.setPosition({
            x,
            chartBottom - barHeight
        });

        bar.setFillColor(sf::Color(65, 170, 235));
        window.draw(bar);

        drawText(
            window, font,
            to_string(static_cast<int>(percentage)) + "%",
            13, x - 2,
            chartBottom - barHeight - 22,
            sf::Color(190, 220, 255)
        );

        drawText(
            window, font,
            data[i].dayName,
            13, x,
            chartBottom + 10,
            sf::Color(190, 200, 220)
        );
    }
}

void drawPerformanceChart(
    sf::RenderWindow& window,
    sf::Font& font,
    const vector<DailyStat>& data)
{
    drawCard(window, 710, 165, 355, 275);

    drawText(
        window, font,
        "Performance Trend",
        21, 735, 185
    );

    if (data.empty())
    {
        drawText(
            window, font,
            "No performance data.",
            16, 785, 290,
            sf::Color(180, 195, 220)
        );
        return;
    }

    float left = 750;
    float top = 245;
    float width = 275;
    float height = 125;

    vector<sf::Vector2f> points;

    for (size_t i = 0; i < data.size() && i < 7; i++)
    {
        float percentage = getPercentage(data[i]);

        float x = left;

        if (data.size() > 1)
        {
            x += static_cast<float>(i) *
                 (width / static_cast<float>(data.size() - 1));
        }

        float y = top + height -
                  (percentage / 100.0f * height);

        points.push_back({x, y});

        sf::CircleShape point(6);
        point.setOrigin({6, 6});
        point.setPosition({x, y});
        point.setFillColor(sf::Color(80, 220, 170));

        window.draw(point);

        drawText(
            window, font,
            data[i].dayName,
            12, x - 12,
            top + height + 12,
            sf::Color(190, 200, 220)
        );
    }

    for (size_t i = 0; i + 1 < points.size(); i++)
    {
        float dx = points[i + 1].x - points[i].x;
        float dy = points[i + 1].y - points[i].y;

        float lineLength = sqrt(dx * dx + dy * dy);
        float angle = atan2(dy, dx) * 180 / 3.14159265f;

        sf::RectangleShape line({lineLength, 3});

        line.setPosition(points[i]);
        line.setRotation(sf::degrees(angle));
        line.setFillColor(sf::Color(80, 220, 170));

        window.draw(line);
    }
}

void drawSummary(
    sf::RenderWindow& window,
    sf::Font& font,
    const vector<DailyStat>& data)
{
    int total = 0;
    int completed = 0;
    int missed = 0;

    for (const DailyStat& day : data)
    {
        total += day.scheduled;
        completed += day.completed;
        missed += day.missed;
    }

    int pending = max(0, total - completed - missed);

    float percentage = 0;

    if (total > 0)
    {
        percentage = min(
            100.0f,
            static_cast<float>(completed) / total * 100.0f
        );
    }

    drawCard(window, 35, 55, 320, 85);
    drawCard(window, 390, 55, 320, 85);
    drawCard(window, 745, 55, 320, 85);

    drawText(
        window, font,
        "WEEKLY SCHEDULED",
        14, 60, 70,
        sf::Color(180, 195, 220)
    );

    drawText(
        window, font,
        to_string(total),
        28, 60, 93,
        sf::Color(100, 190, 255)
    );

    drawText(
        window, font,
        "COMPLETED ACTIVITIES",
        14, 415, 70,
        sf::Color(180, 195, 220)
    );

    drawText(
        window, font,
        to_string(completed),
        28, 415, 93,
        sf::Color(80, 220, 170)
    );

    drawText(
        window, font,
        "WEEKLY COMPLETION",
        14, 770, 70,
        sf::Color(180, 195, 220)
    );

    drawText(
        window, font,
        to_string(static_cast<int>(percentage)) + "%",
        28, 770, 93,
        sf::Color(255, 195, 90)
    );

    drawCard(window, 35, 470, 1030, 210);

    drawText(
        window, font,
        "Weekly Activity Summary",
        22, 60, 490
    );

    drawText(
        window, font,
        "Completed Activities: " + to_string(completed),
        18, 70, 550,
        sf::Color(80, 220, 170)
    );

    drawText(
        window, font,
        "Missed Activities: " + to_string(missed),
        18, 70, 590,
        sf::Color(255, 110, 110)
    );

    drawText(
        window, font,
        "Pending Activities: " + to_string(pending),
        18, 560, 550,
        sf::Color(255, 195, 90)
    );

    drawText(
        window, font,
        "Scheduled Activities: " + to_string(total),
        18, 560, 590,
        sf::Color(100, 190, 255)
    );
}

int main(int argc, char* argv[])
{
    string profileId = "P001";

    if (argc >= 2)
        profileId = argv[1];

    sf::RenderWindow window(
        sf::VideoMode({WIDTH, HEIGHT}),
        "Elderly Routine Monitor - Weekly Dashboard"
    );

    window.setFramerateLimit(60);

    sf::Font font;

    if (!font.openFromFile("C:/Windows/Fonts/arial.ttf"))
    {
        cout << "Unable to load Arial font!\n";
        return 1;
    }

    while (window.isOpen())
    {
        vector<DailyStat> weeklyData =
            WeeklyHistory::getLastSevenDays(profileId);

        while (const optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
                window.close();
        }

        window.clear(sf::Color(20, 27, 43));

        drawText(
            window, font,
            "ELDERLY ROUTINE MONITOR",
            27, 35, 15,
            sf::Color(100, 190, 255)
        );

        drawText(
            window, font,
            "PROFILE: " + profileId,
            15, 800, 25,
            sf::Color(180, 195, 220)
        );

        drawSummary(window, font, weeklyData);
        drawBarChart(window, font, weeklyData);
        drawPerformanceChart(window, font, weeklyData);

        drawText(
            window, font,
            "WEEKLY ANALYTICS DASHBOARD",
            13, 420, 715,
            sf::Color(150, 165, 190)
        );

        window.display();
    }

    return 0;
}
