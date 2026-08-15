import SwiftUI
import Foundation

enum MaterialType: String, CaseIterable, Codable, Identifiable {
    case alloy = "Сплав", circuit = "Плата", polymer = "Полимер", optics = "Оптика", coil = "Катушка", cable = "Кабель"
    var id:String { rawValue }
    var symbol:String { switch self { case .alloy:"hexagon.fill"; case .circuit:"cpu.fill"; case .polymer:"square.3.layers.3d"; case .optics:"circle.hexagongrid.fill"; case .coil:"hurricane"; case .cable:"cable.connector" } }
    var unitPrice:Int { switch self { case .alloy:7; case .circuit:11; case .polymer:5; case .optics:14; case .coil:9; case .cable:6 } }
}

enum DeviceKind: String, CaseIterable, Codable, Identifiable {
    case relay7="relay7", courier="courier", ghostDial="ghostDial", nightglass="nightglass", patchbox="patchbox", coldcell="coldcell"
    var id:String { rawValue }
    var title:String { switch self { case .relay7:"RELAY-7"; case .courier:"COURIER / 2"; case .ghostDial:"GHOST DIAL"; case .nightglass:"NIGHTGLASS"; case .patchbox:"PATCHBOX N4"; case .coldcell:"COLDCELL" } }
    var subtitle:String { switch self { case .relay7:"Компактный релейный модуль"; case .courier:"Автономный курьерский маяк"; case .ghostDial:"Аналоговый контрольный блок"; case .nightglass:"Оптический диагностический модуль"; case .patchbox:"Полевой коммутационный узел"; case .coldcell:"Стабилизированный энергоблок" } }
    var requirements:[MaterialType:Int] { switch self { case .relay7:[.alloy:2,.circuit:1,.cable:1]; case .courier:[.polymer:2,.circuit:2,.coil:1,.cable:1]; case .ghostDial:[.alloy:2,.circuit:2,.coil:2,.optics:1]; case .nightglass:[.polymer:2,.optics:2,.circuit:2,.cable:1]; case .patchbox:[.alloy:3,.circuit:2,.cable:3]; case .coldcell:[.alloy:3,.coil:3,.polymer:2,.cable:1] } }
    var requiredBench:Int { switch self { case .relay7,.courier:1; case .ghostDial,.patchbox:2; case .nightglass,.coldcell:3 } }
    var buildMinutes:Int { switch self { case .relay7:3; case .courier:4; case .ghostDial:5; case .nightglass:6; case .patchbox:5; case .coldcell:6 } }
    var baseValue:Int { switch self { case .relay7:62; case .courier:94; case .ghostDial:138; case .nightglass:176; case .patchbox:154; case .coldcell:198 } }
}

struct Order: Identifiable, Codable, Equatable { let id:Int; let client:String; let device:DeviceKind; let reward:Int; let urgent:Bool; let note:String }
enum GameSection:String,CaseIterable,Identifiable { case workshop="Мастерская",orders="Заказы",market="Рынок",locker="Шкаф"; var id:String{rawValue}; var icon:String{switch self{case .workshop:"wrench.and.screwdriver.fill";case .orders:"list.clipboard.fill";case .market:"shippingbox.fill";case .locker:"archivebox.fill"}} }
enum GameEvent { case inspect,salvage,sort,calibrate,craft(DeviceKind),test(DeviceKind),deliver(Bool),buy,upgrade,crate }
struct TutorialStep:Identifiable{let id:Int;let title:String;let body:String;let goal:Int;let hint:String}

let tutorialSteps:[TutorialStep] = [
 .init(id:0,title:"Возьми первую вещь",body:"Нажми на предмет в завале, затем обязательно нажми «ВЗЯТЬ». Только предмет из рюкзака можно разбирать.",goal:1,hint:"ПРЕДМЕТ → ВЗЯТЬ"),
 .init(id:1,title:"Разбери три предмета",body:"Выбери вещь в рюкзаке и нажми «РАЗОБРАТЬ». Повтори с тремя разными предметами.",goal:3,hint:"РЮКЗАК → ПРЕДМЕТ → РАЗОБРАТЬ ×3"),
 .init(id:2,title:"Отсортируй пять деталей",body:"После разбора появляются партии сырья. Отсортируй пять штук — каждая даст материал.",goal:5,hint:"СОРТИРОВАТЬ ×5"),
 .init(id:3,title:"Запусти стенд",body:"Нажми «ВКЛЮЧИТЬ СТЕНД». Лиса оставит учебный набор материалов для первой сборки.",goal:1,hint:"ВКЛЮЧИТЬ СТЕНД"),
 .init(id:4,title:"Собери RELAY-7",body:"Поставь пять узлов, выставь пайку 40–65° и нажми «СОБРАТЬ УСТРОЙСТВО».",goal:1,hint:"5 УЗЛОВ → ПАЙКА → СОБРАТЬ"),
 .init(id:5,title:"Проверь RELAY-7",body:"Теперь нажми «СТЕНД-ТЕСТ». Тест реально регистрируется и переводит обучение дальше.",goal:1,hint:"СТЕНД-ТЕСТ"),
 .init(id:6,title:"Сдай первый заказ",body:"Нажми «К ЗАКАЗАМ», выбери заказ Сойки на RELAY-7 и нажми «СДАТЬ».",goal:1,hint:"К ЗАКАЗАМ → СОЙКА → СДАТЬ"),
 .init(id:7,title:"Рынок проснулся",body:"Купи три единицы любых материалов.",goal:3,hint:"РЫНОК → КУПИТЬ ×3"),
 .init(id:8,title:"Тихий курьер",body:"Собери COURIER / 2.",goal:1,hint:"МАСТЕРСКАЯ → COURIER / 2"),
 .init(id:9,title:"Доска заказов",body:"Закрой ещё два заказа.",goal:2,hint:"СОБРАТЬ → ТЕСТ → СДАТЬ ×2"),
 .init(id:10,title:"Нормальный инструмент",body:"Подними верстак до второго уровня.",goal:1,hint:"УЛУЧШИТЬ ВЕРСТАК"),
 .init(id:11,title:"Шкала в темноте",body:"Собери GHOST DIAL.",goal:1,hint:"GHOST DIAL"),
 .init(id:12,title:"Без возвратов",body:"Проведи три теста любых устройств.",goal:3,hint:"СТЕНД-ТЕСТ ×3"),
 .init(id:13,title:"Красная карточка",body:"Закрой один срочный заказ.",goal:1,hint:"СРОЧНО → СДАТЬ"),
 .init(id:14,title:"Складской лот",body:"Возьми один смешанный лот материалов.",goal:1,hint:"РЫНОК → СКЛАДСКОЙ ЛОТ"),
 .init(id:15,title:"Серия",body:"Собери четыре устройства подряд.",goal:4,hint:"ЛЮБЫЕ СБОРКИ ×4"),
 .init(id:16,title:"Имя на районе",body:"Закрой четыре заказа.",goal:4,hint:"СДАТЬ ×4"),
 .init(id:17,title:"Первая смена",body:"Доведи репутацию до 12.",goal:12,hint:"ЗАКАЗЫ ПОВЫШАЮТ РЕПУТАЦИЮ")
]

struct GameSave:Codable{var credits:Int;var reputation:Int;var heat:Int;var shiftMinute:Int;var benchLevel:Int;var benchOnline:Bool;var inspected:Bool;var unsortedScrap:Int;var inventory:[String:Int];var devices:[String:Int];var tested:[String:Int];var tutorialIndex:Int;var tutorialProgress:Int;var nextOrderID:Int;var orders:[Order];var totalBuilt:Int;var totalDelivered:Int;var assistMode:Bool}

@MainActor final class GameState:ObservableObject{
 @Published var inSession=false;@Published var section:GameSection=.workshop;@Published var selectedDevice:DeviceKind=.relay7;@Published var credits=80;@Published var reputation=0;@Published var heat=0;@Published var shiftMinute=0;@Published var benchLevel=1;@Published var benchOnline=false;@Published var inspected=false;@Published var unsortedScrap=0;@Published var inventory:[String:Int]=[:];@Published var devices:[String:Int]=[:];@Published var tested:[String:Int]=[:];@Published var tutorialIndex=0;@Published var tutorialProgress=0;@Published var orders:[Order]=[];@Published var nextOrderID=1;@Published var totalBuilt=0;@Published var totalDelivered=0;@Published var assistMode=true;@Published var feed:[String]=[];@Published var toast:String?
 private let saveKey="underforge.save.v2"
 init(){if hasSave{load(openSession:false)}}
 var hasSave:Bool{UserDefaults.standard.data(forKey:saveKey) != nil};var currentTutorial:TutorialStep?{tutorialIndex<tutorialSteps.count ? tutorialSteps[tutorialIndex]:nil};var tutorialFinished:Bool{tutorialIndex>=tutorialSteps.count};var displayedGoal:Int{currentTutorial?.goal ?? 1};var shiftClock:String{let t=20*60+shiftMinute;return String(format:"%02d:%02d",(t/60)%24,t%60)}
 func count(_ m:MaterialType)->Int{inventory[m.rawValue,default:0]};func deviceCount(_ k:DeviceKind)->Int{devices[k.rawValue,default:0]};func testedCount(_ k:DeviceKind)->Int{tested[k.rawValue,default:0]}
 func newGame(){credits=80;reputation=0;heat=0;shiftMinute=0;benchLevel=1;benchOnline=false;inspected=false;unsortedScrap=0;inventory=[:];devices=[:];tested=[:];tutorialIndex=0;tutorialProgress=0;nextOrderID=1;totalBuilt=0;totalDelivered=0;assistMode=true;feed=["20:00  Гараж открыт."];orders=[];seedOrders();section=.workshop;selectedDevice=.relay7;inSession=true;save()}
 func continueGame(){load(openSession:true)};func leaveToMenu(){save();inSession=false}
 func inspectPile(){guard !inspected else{return};inspected=true;tick(1);log("Первый предмет лежит в рюкзаке.");register(.inspect)}
 func salvage(){guard inspected else{show("Сначала выбери предмет и нажми ВЗЯТЬ");return};unsortedScrap += 2;tick(2);log("Предмет разобран: детали отправлены в лоток.");register(.salvage)}
 func sortScrap(){guard unsortedScrap>0 else{show("Сначала разбери предмет из рюкзака");return};unsortedScrap-=1;let m=MaterialType.allCases.randomElement() ?? .alloy;add(m,amount:1);tick(1);log("Сортировка: получен материал «\(m.rawValue)».");register(.sort)}
 func calibrateBench(){guard !benchOnline else{return};benchOnline=true;ensureRelayTrainingKit();tick(2);log("Стенд включён. Лиса оставила комплект для RELAY-7.");register(.calibrate)}
 private func ensureRelayTrainingKit(){for (m,n) in DeviceKind.relay7.requirements{let missing=max(0,n-count(m));if missing>0{add(m,amount:missing)}}}
 func canCraft(_ k:DeviceKind)->Bool{benchOnline && benchLevel>=k.requiredBench && k.requirements.allSatisfy{count($0.key)>=$0.value}}
 func craft(_ k:DeviceKind){guard benchOnline else{show("Сначала включи стенд");return};guard benchLevel>=k.requiredBench else{show("Нужен верстак уровня \(k.requiredBench)");return};guard k.requirements.allSatisfy({count($0.key)>=$0.value}) else{show("Не хватает материалов — открой Рынок или разбери ещё хлам");return};for(m,n)in k.requirements{add(m,amount:-n)};devices[k.rawValue,default:0]+=1;totalBuilt+=1;tick(k.buildMinutes);selectedDevice=k;log("\(k.title) собран. Следующий шаг — СТЕНД-ТЕСТ.");register(.craft(k))}
 func test(_ k:DeviceKind){let built=deviceCount(k),done=testedCount(k);guard built>done else{show("Сначала нажми СОБРАТЬ УСТРОЙСТВО");return};tested[k.rawValue,default:0]+=1;tick(2);log("\(k.title) прошёл стенд-тест. Теперь сдай заказ.");register(.test(k))}
 func deliver(_ o:Order){guard testedCount(o.device)>0 else{show("Сначала собери и протестируй \(o.device.title)");return};devices[o.device.rawValue,default:0]-=1;tested[o.device.rawValue,default:0]-=1;credits+=o.reward;reputation+=o.urgent ? 2:1;heat=min(100,max(0,heat+(o.urgent ? 3:1)));totalDelivered+=1;tick(2);orders.removeAll{$0.id==o.id};log("Заказ #\(o.id) закрыт. +€\(o.reward).");appendOrder(forceUrgent:false);register(.deliver(o.urgent))}
 func buy(_ m:MaterialType){guard credits>=m.unitPrice else{show("Не хватает денег");return};credits-=m.unitPrice;add(m,amount:1);tick(1);register(.buy)}
 func buyCrate(){guard credits>=45 else{show("Лот стоит €45");return};credits-=45;for m in MaterialType.allCases{add(m,amount:Int.random(in:1...2))};tick(2);register(.crate)}
 func upgradeBench(){let cost=benchLevel==1 ? 90:180;guard benchLevel<3 else{return};guard credits>=cost else{show("Улучшение стоит €\(cost)");return};credits-=cost;benchLevel+=1;tick(3);register(.upgrade)}
 func addStarterMaterialsIfStuck(){if assistMode && tutorialIndex==4{ensureRelayTrainingKit();save()}}
 private func add(_ m:MaterialType,amount:Int){inventory[m.rawValue,default:0]=max(0,inventory[m.rawValue,default:0]+amount)}
 private func register(_ event:GameEvent){guard let step=currentTutorial else{save();return};var matched=false;switch(step.id,event){case(0,.inspect):matched=true;case(1,.salvage):matched=true;case(2,.sort):matched=true;case(3,.calibrate):matched=true;case(4,.craft(.relay7)):matched=true;case(5,.test(.relay7)):matched=true;case(6,.deliver):matched=true;case(7,.buy):matched=true;case(8,.craft(.courier)):matched=true;case(9,.deliver):matched=true;case(10,.upgrade):matched=true;case(11,.craft(.ghostDial)):matched=true;case(12,.test):matched=true;case(13,.deliver(true)):matched=true;case(14,.crate):matched=true;case(15,.craft):matched=true;case(16,.deliver):matched=true;default:break};if step.id==17{tutorialProgress=min(step.goal,reputation);matched=true}else if matched{tutorialProgress+=1};if matched && tutorialProgress>=step.goal{tutorialIndex+=1;tutorialProgress=0;if tutorialIndex==4{ensureRelayTrainingKit()};if tutorialIndex==13 && !orders.contains(where:{$0.urgent}){appendOrder(forceUrgent:true)};if tutorialIndex<tutorialSteps.count{show("ДАЛЬШЕ: \(tutorialSteps[tutorialIndex].hint)")}else{show("ОБУЧЕНИЕ ЗАВЕРШЕНО")}};save()}
 private func tick(_ m:Int){shiftMinute+=m;if heat>0 && shiftMinute%10==0{heat-=1}}
 private func log(_ s:String){feed.insert("\(shiftClock)  \(s)",at:0);if feed.count>18{feed.removeLast()}}
 private func show(_ s:String){toast=s;Task{@MainActor in try? await Task.sleep(for:.seconds(2.5));if self.toast==s{self.toast=nil}}}
 private func seedOrders(){orders=[Order(id:1,client:"Сойка",device:.relay7,reward:84,urgent:false,note:"Первая проверочная партия"),Order(id:2,client:"Курьер 9",device:.courier,reward:122,urgent:false,note:"Заберут у ворот"),Order(id:3,client:"Радиорынок 14",device:.relay7,reward:108,urgent:true,note:"Нужна быстрая проверка")];nextOrderID=4}
 private func appendOrder(forceUrgent:Bool){let unlocked=DeviceKind.allCases.filter{$0.requiredBench<=benchLevel};let k=unlocked.randomElement() ?? .relay7;let clients=["Сойка","Радиорынок 14","Северный склад","Курьер 9","Ломбард «Шум»","Мастер К."];let urgent=forceUrgent || Int.random(in:0...4)==0;orders.append(Order(id:nextOrderID,client:clients.randomElement()!,device:k,reward:k.baseValue+(urgent ? k.baseValue/3:Int.random(in:0...20)),urgent:urgent,note:"Проверить на стенде"));nextOrderID+=1}
 func save(){let p=GameSave(credits:credits,reputation:reputation,heat:heat,shiftMinute:shiftMinute,benchLevel:benchLevel,benchOnline:benchOnline,inspected:inspected,unsortedScrap:unsortedScrap,inventory:inventory,devices:devices,tested:tested,tutorialIndex:tutorialIndex,tutorialProgress:tutorialProgress,nextOrderID:nextOrderID,orders:orders,totalBuilt:totalBuilt,totalDelivered:totalDelivered,assistMode:assistMode);if let d=try?JSONEncoder().encode(p){UserDefaults.standard.set(d,forKey:saveKey)}}
 private func load(openSession:Bool){guard let d=UserDefaults.standard.data(forKey:saveKey),let p=try?JSONDecoder().decode(GameSave.self,from:d)else{return};credits=p.credits;reputation=p.reputation;heat=p.heat;shiftMinute=p.shiftMinute;benchLevel=p.benchLevel;benchOnline=p.benchOnline;inspected=p.inspected;unsortedScrap=p.unsortedScrap;inventory=p.inventory;devices=p.devices;tested=p.tested;tutorialIndex=p.tutorialIndex;tutorialProgress=p.tutorialProgress;nextOrderID=p.nextOrderID;orders=p.orders;totalBuilt=p.totalBuilt;totalDelivered=p.totalDelivered;assistMode=p.assistMode;if orders.isEmpty{seedOrders()};inSession=openSession}
}
