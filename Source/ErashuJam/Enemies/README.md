# Gölet karşılaşması

`EnemyEncounter` mevcut düşman takibini, yakın saldırıyı, sağlık ve ölümü, XP kazanımını, uzuv seçimini ve yenilgi ekranını yönetir. Spawn zamanlamasını kendi `PondSpawnDirector` bileşenine verir. `EnemyEncounterSubsystem` dünyada tek bir karşılaşmaya izin verir ve `DefaultGame.ini` içindeki `AutoStartMaps` listesinden mevcut prototip haritalarını başlatır. Haritaya yerleştirilmiş bir karşılaşma varsa otomatik aktör oluşturulmaz.

## Editörde kurulum

1. Haritaya bir **Enemy Encounter** yerleştirin. **Health Class** alanına mevcut `BPC_Health`, **Enemy Class** alanına varyantların ortak kullanacağı `BP_EnemyCharacter` sınıfını verin. Her varyant kendi **Character Class** alanında bu sınıfı geçersiz kılabilir. Kullanılan sınıflar karşılaşma başında hazırlanır.
2. Karşılaşmanın **Spawn Settings** ve **Variants** alanlarını düzenleyin veya tekrar kullanılabilir bir **Pond Spawn Data** Data Asset oluşturup **Spawn Data** alanına atayın. Data Asset her iki alanın yerini alır. **Max Alive** ve **Spawn Min/Max Distance** her karşılaşma aktöründe ayarlanır.
   Her varyantın **Visual Mesh** ve **Loop Animation** alanları düşman görünümünü belirler. Varsayılan varyantlar Caner'in su böceği, dalgıç böcek, halka böceği, kızıl/kaya/kütük kerevit ve küçük balıkçıl iskeletli meshlerini kullanır. **Marker Mesh**, **Marker Rotation** ve **Marker Scale** alanları eski şekil işaretleri için yedek olarak kalır. Caner klasöründe balık mesh'i olmadığından Chaser geçici olarak su böceği görünümünü kullanır.
3. Girişlere **Pond Spawn Point** aktörleri yerleştirin. Aynı geçidi paylaşan noktalar aynı **Route** değerini kullanır. **Families**, **Surfaces** ve **Region** ile noktaları filtreleyin. Örneğin kıyıya balık, kayaya kerevit, su kenarına su böceği, açık kıyı ve sazlığa balıkçıl atayabilirsiniz. Boş aile ve zemin listeleri tüm değerleri kabul eder. **Water** için yüzebilen bir düşman ve noktanın içinde bulunduğu **Water Volume**, **Air** için uçabilen bir düşman gerekir.
4. Kaçış yollarına **Escape Anchor** işaretli noktalar ekleyin ve **Route** verin. Sadece çıkış olarak kullanılan noktalarda **Allow Spawn** kapatılabilir. Çıkışın oyuncudan erişilebilir olması gerekir. NavMesh kullanılmayan düz çıkışlar için **Allow Ground Escape** ile zemin ve engel kontrolünü açabilirsiniz. Aynı rotada aktif düşman veya bekleyen uyarı varken o rota açık sayılmaz. Geçerli giriş veya açık çıkış yoksa grup ertelenir.
5. **Warning Seconds** doğuş öncesindeki rezervasyon süresini, **Arrival Attack Delay** doğan düşmanın saldırı gecikmesini belirler. Doğuş göstergesi varsayılan olarak kapalıdır. **Use Screen Warning** ve **Warning Effect** ile doğuş göstergesi eklenebilir. **On Spawn Warning** ve **On Spawn Warning Resolved** olayları özel UI veya VFX için aynı kimliği iletir. **Pond Enemy** arayüzü **On Pond Combat Ready** olayını sağlar.
6. **Vision Settings** sis geçişini ve takılı kafa başına kamera uzaklığını kontrol eder. Saldırı menzili ve sis aynı menzil hesabını kullanır. **Show Arena Warning Circle** ve **Show Arena Warning Line** saldırı işaretlerini sisin üstünde gösterir.

Yerleştirilmiş noktası bulunmayan otomatik prototip haritaları oyuncu çevresinde sekiz yön grubu kullanır. NavMesh bulunamadığında zemin, kapsül boşluğu ve yürünebilir bir çıkış aranır. Kayıtlı noktaların olduğu haritalar bu düzeni devreye sokmaz.

## Boss

`BP_EnemyCharacter` sınıfından bir alt Blueprint (ör. `BP_Boss`) oluşturun ve ona **Pond Boss** bileşenini ekleyin. Boss'u haritaya yerleştirin veya oyun sırasında spawn edin; bileşen kendini aktif karşılaşmaya kaydeder ve diğer düşmanlarla aynı hareket, yakın saldırı, sağlık ve XP akışını kullanır.

- Görünüm varsayılan olarak `/Game/MainJam/Boss/Heron` altındaki uzun gagalı balıkçıl modelidir. **Boss Mesh** karakterin `Mesh` bileşenine takılır, aktördeki diğer görünür mesh'ler gizlenir. **Mesh Offset / Rotation / Scale** modeli kapsüle hizalar. **Walk Animation** boss hareket ederken döner, durunca o pozda bekler. **Attack Animation** yakın saldırı hazırlığında ve alan saldırısı atılırken **Attack Animation Rate** hızında oynar.
- **Body Scale** aktörü büyütür. Yakın saldırı menzili büyüyen kapsülün kenarından ölçülür.
- **Health Scale**, **Damage Scale** ve **Speed Scale** varyant ölçekleriyle aynı şekilde uygulanır.
- Boss kayıt olunca ekranın altında **Boss Name** ile birlikte kendi can barı açılır; ölünce kapanır.
- **Attack Speed Scale** yakın saldırının hazırlık ve bekleme süresini böler (varsayılan 2, iki kat hızlı vurur).
- Alan saldırısı: **Area Attack Interval** aralıklarla oyuncunun bulunduğu yere **Area Radius** yarıçaplı kırmızı bir çember koyar. Çember **Area Warning Seconds** boyunca dolar, sonra içindeki oyuncuya **Area Damage** hasar verir. Her saldırıda **Area Strikes Per Attack** çember art arda düşer ve **Area Lead Seconds** kadar hareket yönüne önden nişan alınır. **Area Cast Distance** dışındaki oyuncuya saldırmaz. Renkler **Area Outer/Fill Color**, malzeme **Area Material** ile değiştirilebilir.
- **On Area Attack Warning**, **On Area Attack Impact** ve **On Boss Defeated** olayları ses ve VFX bağlamak içindir. **Trigger Area Attack** saldırıyı hemen başlatır.

### Boss aşaması ve kazanma

Karşılaşmanın **Encounter → Boss** ayarları boss'u otomatik getirir:

- Beş uzuv takılınca gövde evrim geçirir. Oyuncu **Evolutions Before Boss** (varsayılan 2) kez evrim geçirdikten sonra üçüncü evrim gerçekleşmez, onun yerine boss aşaması başlar. Sunulacak gelişim kalmadığında da boss gelir. Bundan sonra yeni gelişim açılmaz. Sınır, LimbManager'daki **Max Evolutions** ve **On Evolution Limit Reached** üzerinden uygulanır. **Stop Spawns During Boss** açıksa yeni dalga gelmez, sahadaki düşmanlar kalır.
- **Boss Spawn Delay** saniye sonra boss oyuncudan **Boss Spawn Distance** uzaklıkta, duvar arkasında olmayan bir noktada doğar. **Boss Class** boşsa **Enemy Class** kullanılır ve üzerine Pond Boss bileşeni eklenir.
- Boss ölünce oyun kazanılır: oyuncu hasar almaz, kısa bir beklemeden sonra **Kazandın!** ekranı açılır (R ile tekrar oyna). **On Boss Spawned** ve **On Encounter Won** olayları ek UI ve sesler içindir. **Start Boss Phase** boss aşamasını elle başlatır.

## Varsayılan dalga

| Süre | Grup |
| --- | --- |
| 0–4 sn | Bütçe elverdiğinde 0,75–1,1 sn arayla açılış grupları |
| 4–18 sn | 1–1,45 sn arayla çift takipçi veya takipçi ve rota tutucu |
| 18–30 sn | 1,7–2,2 sn arayla baskı grupları. İkinci kademe düşmanlar ve elit açıldıkça havuza girer |
| 30–34 sn | Takviyesiz toparlanma |

Dalgaların tehdit bütçeleri sırasıyla 5, 6, 7 ve 8’dir. Son dalga ayarı tekrar kullanılır. Varsayılan kademe maliyetleri 1, 2 ve 4’tür. Elit dördüncü dalgada açılır. Aynı anda en fazla bir elit aktif veya beklemede olabilir. **Rotate Group Patterns** açıkken eşit büyüklükteki gruplar sırayla kullanılır. Boş yuva veya geçerli giriş azaldığında daha küçük gruplar denenir.

Uyarılar tehdidi ve aktör yuvasını önceden ayırır. Başarılı doğuş puanı aktif tehdide taşır. Başarısız doğuş, uyarı iptali, ölüm veya despawn ilgili puanı geri verir. Uzuv seçimi uyarıları iptal eder ve seçim kapanınca ayarlanan gecikmeden sonra tek bir yeni kontrol başlatır.

Mevcut prototip otomatik saldırı, oyuncu kontrolcüsünden gelen son vuruşun XP vermesi ve seviye atlayınca uzuv seçiminin açılması korunur. Gerçek oyuncu saldırısı bağlandığında `Apply Damage` çağrısının **Event Instigator** alanına oyuncunun kontrolcüsünü verin ve prototip otomatik saldırıyı kapatın.
