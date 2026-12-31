import Foundation
import Testing

@testable import GinaKit

@Test func timesAndTitlesAreTheConsoles() {
    #expect(Kitchen.left(12 * 60 + 30) == "12:30")
    #expect(Kitchen.left(9660) == "2:41:00")
    #expect(Kitchen.length(minutes: 90) == "1 h 30 min")
    #expect(Kitchen.adjust(minutes: 10, by: 1) == 15)
    #expect(Kitchen.adjust(minutes: 1, by: -1) == 1)
    #expect(Kitchen.title("  rugbrød ") == "RUGBRØD")
    #expect(Kitchen.title("🍞") == "")
}

@Test func theBreadIsTheConsoles() {
    var bake = Bake()
    #expect(bake.parts == [Part(grams: "500", name: "flour"), Part(grams: "375", name: "water"),
                           Part(grams: "100", name: "sourdough"), Part(grams: "10", name: "salt")])
    bake.adjustFlour(1)
    bake.adjustWater(-1)
    #expect(bake.flourG == 550 && bake.waterPct == 74)
    // Its file is the console's: read back, it is the same bake.
    #expect(bake.file.contains("flour = 550"))
    #expect(Bake(file: bake.file) == bake)
}

@Test func aStepThatRangLeadsToTheNext() {
    let now = Date(timeIntervalSince1970: 1000)
    var bake = Bake()
    #expect(bake.next == nil)
    let titles = Bake.steps.prefix(3).map { step in
        let title = bake.start(step, now: now)!
        #expect(bake.next == step) // it runs, or was stopped and can be started again
        bake.ended(title: title, at: now)
        return title
    }
    #expect(titles == ["PREFERMENT", "FIRST STRETCH", "COIL FOLD 1"])
    #expect(bake.next?.name == "COIL FOLD") // again and again, until the fridge
    bake.ended(title: "RICE", at: now) // not the bake's
    #expect(bake.next?.name == "COIL FOLD" && bake.folds == 1)
}

@Test func theStepsCountTheFolds() {
    let now = Date(timeIntervalSince1970: 1000)
    var bake = Bake()
    #expect(Bake.steps.map(\.name) == ["PREFERMENT", "FIRST STRETCH", "COIL FOLD", "COLD RETARD"])
    #expect(Bake.steps.map(\.minutes) == [20, 30, 60, 0])
    let fold = Bake.steps[2]
    #expect(bake.start(fold, now: now) == "COIL FOLD 1")
    #expect(bake.start(fold, now: now) == "COIL FOLD 2")
    #expect(bake.isUnderWay)
    bake.removed(title: "COIL FOLD 2", now: now)
    #expect(bake.folds == 1)
    bake.removed(title: "RICE", now: now) // not the bake's
    #expect(bake.folds == 1)
    bake.expire(running: false, now: now.addingTimeInterval(3600))
    #expect(bake.isUnderWay)
    bake.expire(running: false, now: now.addingTimeInterval(13 * 3600))
    #expect(!bake.isUnderWay)
    _ = bake.start(fold, now: now)
    #expect(bake.start(Bake.steps[3], now: now) == nil)
    #expect(!bake.isUnderWay && bake.folds == 0)
}

@Test func thePizzaIsTheConsoles() {
    var pizza = Pizza()
    #expect(pizza.lines.map(\.name) == ["BALLS", "EACH", "WATER", "RISING", "SOURDOUGH", "SALT"])
    #expect(pizza.lines.map(\.value) == ["4", "265 g", "62 %", "SOURDOUGH", "20 %", "3.0 %"])
    #expect(pizza.parts.map(\.name) == ["flour", "water", "sourdough", "salt"])
    let four = pizza.parts[0]
    pizza.adjust(pizza.lines[0], 1)
    #expect(pizza.lines[0].value == "5" && pizza.parts[0] != four)
    // The rising goes round, and the hybrid has a line more.
    pizza.adjust(pizza.lines[3], 1)
    #expect(pizza.lines[3].value == "DRY YEAST" && pizza.lines[4].name == "DRY YEAST")
    pizza.adjust(pizza.lines[3], 1)
    #expect(pizza.lines.count == 7)
    #expect(Pizza(file: pizza.file) == pizza)
}

@Test func aStepIsWordedAsWhatItRunsToward() {
    // The titles are what the bake, its record and the kitchen display go by: only the words around them differ.
    #expect(["PREFERMENT", "FIRST STRETCH", "COIL FOLD 2"].map(StepWords.wait) == ["MIX THE DOUGH IN", "FIRST STRETCH IN", "COIL FOLD 2 IN"])
    #expect(["PREFERMENT", "FIRST STRETCH", "COIL FOLD 12"].map(StepWords.due)
        == ["Time to mix the dough", "Time for the first stretch", "Time for coil fold 12"])
    #expect(["PREFERMENT", "FIRST STRETCH", "COIL FOLD 2"].map { StepWords.when($0, "15.30") } == ["mix at 15.30", "stretch at 15.30", "fold at 15.30"])
    // Any other timer is as it was, one that only looks like a step too.
    for title in ["OVEN", "COIL FOLD", "COIL FOLD X", "COIL FOLD 0", "BREAD FOLD 2", "PIZZA RISE"] {
        #expect(!StepWords.isStep(title) && StepWords.wait(title) == title && StepWords.due(title) == "\(title) is done")
        #expect(StepWords.when(title, "15.30") == "rings at 15.30")
    }
    // The button says what was done before it, if that is known.
    // The starter's timer is read as the levain, and kept as it was.
    #expect(StepWords.shown("STARTER") == "LEVAIN" && StepWords.shown("PIZZA RISE") == "PIZZA RISE")
    #expect(StepWords.wait("STARTER") == "LEVAIN" && StepWords.due("STARTER") == "LEVAIN is done")
    #expect(Loose.starter.title == "STARTER" && !StepWords.isStep("STARTER"))
    #expect(StepWords.start(step: 0, folds: 0, before: false) == "START THE WAIT")
    #expect(StepWords.start(step: 1, folds: 0, before: true) == "MIXED, START THE WAIT")
    #expect(StepWords.start(step: 2, folds: 0, before: true) == "STRETCH DONE, START THE WAIT")
    #expect(StepWords.start(step: 2, folds: 0, before: false) == "START THE WAIT") // the stretch was left out
    #expect(StepWords.start(step: 2, folds: 3, before: true) == "FOLD 3 DONE, START THE WAIT")
}
