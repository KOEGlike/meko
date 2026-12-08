use iced::futures::stream;
use iced::widget::{button, column, text};
use iced::{Element, Subscription, Task};
use std::time::Duration;

#[derive(Debug, Default, Clone, Copy)]
struct Counter {
    value: i64,
}

#[derive(Debug, Clone, Copy)]
enum Message {
    Increment,
    Decrement,
    Tick,
}

impl Counter {
    fn update(&mut self, message: Message) {
        match message {
            Message::Increment | Message::Tick => {
                self.value += 1;
            }
            Message::Decrement => {
                self.value -= 1;
            }
        }
    }

    fn view(&self) -> Element<'_, Message> {
        column![
            button("+")
                .on_press(Message::Increment)
                .style(button::secondary),
            text(self.value),
            button("-").on_press(Message::Decrement),
        ]
        .into()
    }

    fn subscription(&self) -> Subscription<Message> {
        Subscription::run(ticker)
    }
}

fn ticker() -> impl stream::Stream<Item = Message> {
    stream::unfold(
        {
            let start = tokio::time::Instant::now() + Duration::from_secs(1);
            let mut interval = tokio::time::interval_at(start, Duration::from_secs(1));
            interval.set_missed_tick_behavior(tokio::time::MissedTickBehavior::Skip);
            interval
        },
        |mut interval| async move {
            interval.tick().await;
            Some((Message::Tick, interval))
        },
    )
}

fn main() -> Result<(), iced::Error> {
    iced::application(Counter::default, Counter::update, Counter::view)
        .subscription(Counter::subscription)
        .run()
}
