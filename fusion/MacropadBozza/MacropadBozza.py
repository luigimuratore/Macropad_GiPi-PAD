"""Fusion 360: crea una bozza modificabile, quote in millimetri.
Eseguire tramite Utilità > Componenti aggiuntivi > Script e componenti aggiuntivi.
"""
import adsk.core, adsk.fusion, traceback


def run(context):
    ui = None
    try:
        app = adsk.core.Application.get()
        ui = app.userInterface
        app.documents.add(adsk.core.DocumentTypes.FusionDesignDocumentType)
        design = adsk.fusion.Design.cast(app.activeProduct)
        design.designType = adsk.fusion.DesignTypes.ParametricDesignType
        root = design.rootComponent
        xy = root.xYConstructionPlane
        def value_mm(mm):
            return adsk.core.ValueInput.createByString(str(mm) + ' mm')
        def plane(z, name):
            if z == 0:
                return xy
            inp = root.constructionPlanes.createInput()
            inp.setByOffset(xy, value_mm(z))
            p = root.constructionPlanes.add(inp)
            p.name = name
            return p
        def rectangle(sketch, x1, y1, x2, y2):
            return sketch.sketchCurves.sketchLines.addTwoPointRectangle(
                adsk.core.Point3D.create(x1/10, y1/10, 0),
                adsk.core.Point3D.create(x2/10, y2/10, 0))
        def sketch_on(p, name):
            s = root.sketches.add(p)
            s.name = name
            return s
        def extrude(prof, mm, op, name):
            exts = root.features.extrudeFeatures
            inp = exts.createInput(prof, op)
            inp.setDistanceExtent(False, value_mm(mm))
            ext = exts.add(inp)
            ext.name = name
            return ext
        new = adsk.fusion.FeatureOperations.NewBodyFeatureOperation
        join = adsk.fusion.FeatureOperations.JoinFeatureOperation
        cut = adsk.fusion.FeatureOperations.CutFeatureOperation
        s = sketch_on(xy, 'Fondo 160 x 145')
        rectangle(s, 0, 0, 160, 145)
        base = extrude(s.profiles.item(0), 3, new, 'Fondo 3 mm')
        base.bodies.item(0).name = 'Vaschetta'
        p3 = plane(3, 'Piano pareti')
        s = sketch_on(p3, 'Perimetro pareti')
        rectangle(s, 0, 0, 160, 145)
        rectangle(s, 3, 3, 157, 142)
        # The ring profile is the one with two loops (outer boundary and hole).
        ring = next(p for p in s.profiles if p.profileLoops.count == 2)
        extrude(ring, 22, join, 'Pareti alte 22 mm')
        # Rear wall recess: provisional, confirm USB-C position on the actual board.
        s = sketch_on(p3, 'Passaggio USB-C provvisorio')
        rectangle(s, 20, 142, 34, 145)
        extrude(s.profiles.item(0), 10, cut, 'Taglio USB-C')
        p25 = plane(25, 'Piano piastra superiore')
        s = sketch_on(p25, 'Piastra superiore 160 x 145')
        rectangle(s, 0, 0, 160, 145)
        lid = extrude(s.profiles.item(0), 3, new, 'Piastra 3 mm')
        lid.bodies.item(0).name = 'Piastra superiore'
        def rect_cut(name, x1, y1, x2, y2):
            s = sketch_on(p25, name)
            rectangle(s, x1, y1, x2, y2)
            extrude(s.profiles.item(0), 3, cut, name)
        def circle_cut(name, x, y, diameter):
            s = sketch_on(p25, name)
            s.sketchCurves.sketchCircles.addByCenterRadius(adsk.core.Point3D.create(x/10,y/10,0), diameter/20)
            extrude(s.profiles.item(0), 3, cut, name)
        for r in range(4):
            for c in range(4):
                x, y = 18.5 + 19.05*c, 38 + 19.05*r
                rect_cut('Switch %d%d' % (r+1,c+1), x-7, y-7, x+7, y+7)
        rect_cut('Finestra OLED provvisoria', 12, 119, 44, 135)
        circle_cut('Encoder 1 foro provvisorio', 68, 126, 7.5)
        circle_cut('Encoder 2 foro provvisorio', 103, 126, 7.5)
        circle_cut('LED foro provvisorio', 143, 126, 3.2)
        rect_cut('Fessura slider provvisoria', 126, 22, 132, 98)
        app.activeViewport.fit()
        ui.messageBox('Bozza creata. Salva il progetto in Fusion. Tutti i fori e la posizione USB sono provvisori: misura i componenti prima di stampare.')
    except:
        if ui:
            ui.messageBox('Errore nella creazione della bozza:\n' + traceback.format_exc())
