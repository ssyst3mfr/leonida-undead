// node assembler.js <sortie.html> : met tout dans un seul fichier.
const fs = require('fs'), path = require('path'), r = f => fs.readFileSync(path.join(__dirname, f), 'utf8'), cut = s => s.replace(/^if \(typeof module.*$/gm, '');
const engine = [r('zdr.js'), r('carte.js'), r('exemple.js')].map(cut).join('\n') + '\nZDR.cards(' + r('fiches.json') + ');\n' + r('ouvrier.js'); if (/<\/script/i.test(engine)) throw new Error('</script');
fs.writeFileSync(process.argv[2], r('page.html').replace('/*MOTEUR*/', () => engine)); console.log(process.argv[2], fs.statSync(process.argv[2]).size);
