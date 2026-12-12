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
